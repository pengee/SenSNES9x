/* wave.c - sound output through waveOut. Its functions are looked up while running and everything happens on a thread
 * of its own: if this unit has no waveOut, or it blocks, the game goes on without sound.
 *
 * waveOut alone is not enough on this unit: the car hands its speakers to one app at a time, and a stream that nobody
 * asked for dies unheard however healthy it runs. So while a game plays we also beat once a second to the car's
 * resource service (QtVictoriaIF.dll) for the entertainment output, and hand it back the moment nothing plays - the
 * radio comes back on its own. The service first got mapped for the unit by SensusAndroidAutoPlus (THIRD-PARTY.md);
 * this is our own, music-only use of its published interfaces. Without that DLL - the bench, an older unit - all of
 * it sleeps and waveOut runs plain, as SensusDoom has it. */
#include <ihu/ihu.h>
#include "plat.h"

typedef struct { WORD tag, channels; DWORD rate, bytes_per_second; WORD block, bits, extra; } wave_format;
typedef struct wave_header { char *data; DWORD length, recorded, user, flags, loops; struct wave_header *next; DWORD reserved; } wave_header;
#define DONE 1

#define FRAMES 512
#define BUFFERS 4                                      /* 93 ms in all, at WAVE_RATE */
static short samples[BUFFERS][FRAMES * 2];
static wave_header header[BUFFERS];
static void (*mixer)(short *, int);

/* ---- the car's leave to make sound: three calls of QVICIFResourceStat, one of QVICIFMedia, and the answers ---- */
static void *resources, *media;
static unsigned char (*ask_sound)(void *);                        /* RequestAudioOutputEntertainment */
static unsigned char (*told_stopped)(void *);                     /* ReportStoppedOutEntertainment */
static unsigned char (*which_wave)(void *, int, DWORD *);         /* GetWaveDeviceId; type 4 is what music plays on */
static unsigned char (*no_mute)(void *, int);                     /* RequestSetMuteStatus */
static volatile int ours, want;                                   /* the speakers: the car's answer, our wish */

/* AbstractQVICIFResourceStatCallBack: a destructor and thirteen answers, each a (self, one byte) call on a thread
 * of the car's choosing. Entry 4 says whether the sound is ours, 6 that that changed; 5 says we gave it back.
 * A game has no use for the microphone entries or the second output. */
static void ans_none(void *self, int a) { (void)self; (void)a; }
static void ans_ours(void *self, int a) { (void)self; ours = a & 0xFF; }
static void ans_back(void *self, int a) { (void)self; (void)a; ours = 0; }
static void ans_changed(void *self, int a)
{
  int now = a & 0xFF;
  (void)self;
  if (now != ours) ihu_log(L"[sound] the car's sound is %s", now ? L"ours" : L"another app's");
  ours = now;
}
static void *const answers[14] = { ans_none, ans_none, ans_none, ans_none, ans_ours, ans_back, ans_changed,
                                   ans_none, ans_none, ans_none, ans_none, ans_none, ans_none, ans_none };
static const void *const responder[1] = { answers };              /* such an object is just a pointer to that table */

static void bus_find(void)
{
  HANDLE dll = LoadLibraryW(L"QtVictoriaIF.dll");
  void *(*inst)(void), *(*inst_media)(void);
  unsigned char (*listen)(void *, const void *);
  if (!dll) return;
  inst = GetProcAddressW(dll, L"?GetInstance@QVICIFResourceStat@@SAPAV1@XZ");
  inst_media = GetProcAddressW(dll, L"?GetInstance@QVICIFMedia@@SAPAV1@XZ");
  listen = GetProcAddressW(dll, L"?SetOnEventCallback@QVICIFResourceStat@@QAA_NPAVAbstractQVICIFResourceStatCallBack@@@Z");
  if (!inst || !inst_media || !listen) return;
  resources = inst();
  media = inst_media();
  if (!resources || !media || !(listen(resources, responder) & 0xFF)) { resources = media = 0; return; }
  ask_sound = GetProcAddressW(dll, L"?RequestAudioOutputEntertainment@QVICIFResourceStat@@QBA_NXZ");
  told_stopped = GetProcAddressW(dll, L"?ReportStoppedOutEntertainment@QVICIFResourceStat@@QBA_NXZ");
  which_wave = GetProcAddressW(dll, L"?GetWaveDeviceId@QVICIFMedia@@QBA_NW4QVICIF_SOUND_WAVE_DEVICE_TYPE@1@PAK@Z");
  no_mute = GetProcAddressW(dll, L"?RequestSetMuteStatus@QVICIFMedia@@QAA_N_N@Z");
  ihu_log(L"[sound] QtVictoriaIF answers, asking for the sound %s", ask_sound ? L"works" : L"is lost");
}

static DWORD play(void *unused)
{
  (void)unused;
  HANDLE dll = LoadLibraryW(L"coredll.dll"), out = 0;
  int (*open)(HANDLE *, UINT, const wave_format *, DWORD, DWORD, DWORD) = dll ? GetProcAddressW(dll, L"waveOutOpen") : 0;
  int (*prepare)(HANDLE, wave_header *, UINT) = dll ? GetProcAddressW(dll, L"waveOutPrepareHeader") : 0;
  int (*write)(HANDLE, wave_header *, UINT) = dll ? GetProcAddressW(dll, L"waveOutWrite") : 0;
  if (!open || !prepare || !write) { ihu_log(L"[sound] no waveOut on this unit"); return 0; }
  bus_find();                                                 /* the car's leave: quiet if it has no service for us */
  DWORD dev = 0xFFFFFFFFu, named = 0xFFFFFFFFu;
  if (media && which_wave && (which_wave(media, 4, &named) & 0xFF)) dev = named;
  wave_format f = { 1, 2, WAVE_RATE, WAVE_RATE * 4, 4, 16, 0 };
  int e = open(&out, dev, &f, 0, 0, 0);
  ihu_log(L"[sound] waveOutOpen on device %d: %d", (int)dev, e);
  if (e) return 0;
  for (int i = 0; i < BUFFERS; i++) {
    header[i].data = (char *)samples[i];
    header[i].length = sizeof samples[i];
    if ((e = prepare(out, &header[i], sizeof header[i]))) { ihu_log(L"[sound] waveOutPrepareHeader: %d", e); return 0; }
    header[i].flags |= DONE;
  }
  if (media && no_mute) ihu_log(L"[sound] mute asked off: %d", no_mute(media, 0) & 0xFF);
  {
    unsigned beat = 0;
    int told = 0;
    for (int i = 0; ; i = (i + 1) % BUFFERS) {
      unsigned t = GetTickCount();
      if (want && ask_sound && t - beat >= 1000) {            /* the leave lapses: the car likes to be asked again */
        int r = ask_sound(resources) & 0xFF;
        beat = t;
        if (!told) { told = 1; ihu_log(L"[sound] asked the car for its sound: %d, it says %s", r, ours ? L"ours" : L"not yet"); }
      }
      if (!want && ours) {                                    /* nothing plays any more: hand the speakers back */
        if (told_stopped) told_stopped(resources);
        ours = 0;
        ihu_log(L"[sound] the car's sound handed back");
      }
      while (!(*(volatile DWORD *)&header[i].flags & DONE)) Sleep(5);
      mixer(samples[i], FRAMES);
      header[i].flags &= ~(DWORD)DONE;
      if ((e = write(out, &header[i], sizeof header[i]))) { ihu_log(L"[sound] waveOutWrite: %d, no more sound", e); return 0; }
    }
  }
}

void wave_want(int on) { want = on; }

int wave_start(void (*mix)(short *, int))
{
  DWORD id;
  mixer = mix;
  HANDLE th = CreateThread(0, 0, play, 0, 0, &id);
  if (th) CloseHandle(th);
  return th != 0;
}
