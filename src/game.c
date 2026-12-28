/* game.c - snes9x2010 on a thread of its own: pictures out, pad and commands in.
 *
 * The libretro core is run one retro_run() per picture, like Doom's Tick. It is paced by its own sound: wave.c eats
 * from the ring at the unit's rate, so the thread only waits when the ring gets full. Three buffers change hands
 * without a lock: one the core writes, one the screen shows, and the latest finished one, whose number is in
 * "ready" - as in Doom for Sensus.
 *
 * Unlike the NES, the SNES picture changes size with the game and its mode (256 or 512 wide, 224 to 478 tall with
 * interlace), so the buffers hold each picture tight-packed with its own row length; its size travels with the
 * ready flag and the screen uploads exactly that rectangle. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "plat.h"

extern int host_boot(const char *path);
extern void host_unboot(void);
extern void host_frame(void);
extern double host_fps(void);
extern unsigned host_sample_rate(void);
extern size_t host_state_size(void);
extern int host_state_get(void *buf, size_t n);
extern int host_state_put(const void *buf, size_t n);
extern void *host_sram(size_t *n);

#define FRESH 4u
static unsigned pictures[3][GAME_W * GAME_H];
static unsigned ready = 1, writing = 0, showing = 2;
static int frame_w, frame_h;
volatile unsigned game_pictures;
volatile int game_halted;
volatile int game_playing;
char game_rom_name[128];
volatile unsigned game_notices;
char game_notice[128];

static volatile int place = GAME_HIDDEN;
static unsigned lost;                                       /* time spent halted, which must not pile up */

/* ---- pad: one word of bits, set by the GUI thread and read one button at a time ---- */
static volatile unsigned pad_bits;

void game_pad(int bit, int down)
{
  if (bit < 0 || bit > 15) return;
  for (;;) {
    unsigned old = __atomic_load_n(&pad_bits, __ATOMIC_RELAXED);
    unsigned want = down ? old | (1u << bit) : old & ~(1u << bit);
    if (want == old || __atomic_compare_exchange_n(&pad_bits, &old, want, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) break;
  }
}
int game_pad_bit(int bit) { return (int)((__atomic_load_n(&pad_bits, __ATOMIC_ACQUIRE) >> bit) & 1); }

/* ---- commands from the menu ---- */
#define CMDS 16
static volatile int cmds[CMDS];
static volatile unsigned cmd_in, cmd_out;

void game_command(int cmd)
{
  unsigned at = cmd_in;
  if (at - cmd_out >= CMDS) return;
  cmds[at % CMDS] = cmd;
  __atomic_store_n(&cmd_in, at + 1, __ATOMIC_RELEASE);
}
static int take_command(int *cmd)
{
  if (cmd_out == __atomic_load_n(&cmd_in, __ATOMIC_ACQUIRE)) return 0;
  *cmd = cmds[cmd_out % CMDS];
  __atomic_store_n(&cmd_out, cmd_out + 1, __ATOMIC_RELEASE);
  return 1;
}

/* ---- what to play next, and what plays now ---- */
static char boot_path[300];                                 /* guarded by boot_req: filled before it is set, read after */
static volatile int boot_req;
static char play_path[300];
extern int access(const char *path, int mode);              /* ihu/libc/unistd.h, the same one libc.c provides */
static unsigned stick_checked;                              /* the pull-the-stick watch, in the engine thread */
static int stick_misses;

void game_boot(const char *path)
{
  if (boot_req) return;                                     /* one at a time; the picker needs no queue */
  strncpy(boot_path, path, sizeof boot_path - 1);
  boot_path[sizeof boot_path - 1] = 0;
  __atomic_store_n(&boot_req, 1, __ATOMIC_RELEASE);
}

static void say(const char *fmt, int n)
{
  snprintf(game_notice, sizeof game_notice, fmt, n);
  game_notices++;
}

/* The name shown on the screen: the file's, without its folder and extension. */
static void set_title(const char *path)
{
  const char *base = path, *s, *dot = 0;
  size_t n;
  for (s = path; *s; s++) if (*s == '\\' || *s == '/') base = s + 1;
  for (s = base; *s; s++) if (*s == '.') dot = s;
  n = dot && dot > base ? (size_t)(dot - base) : strlen(base);
  if (n >= sizeof game_rom_name) n = sizeof game_rom_name - 1;
  memcpy(game_rom_name, base, n);
  game_rom_name[n] = 0;
}

/* ---- battery saves and save states, all under the app's data folder ---- */
static void battery_save(void)
{
  size_t n;
  char path[340];
  void *ram = host_sram(&n);
  FILE *f;
  if (!ram || !n || !game_rom_name[0]) return;
  snprintf(path, sizeof path, "saves/%s.sav", game_rom_name);
  f = fopen(path, "wb");
  if (f) { fwrite(ram, 1, n, f); fclose(f); }
}
static void battery_load(void)
{
  size_t n;
  char path[340];
  void *ram = host_sram(&n);
  FILE *f;
  if (!ram || !n || !game_rom_name[0]) return;
  snprintf(path, sizeof path, "saves/%s.sav", game_rom_name);
  f = fopen(path, "rb");
  if (!f) return;
  fread(ram, 1, n, f);                                      /* a short file leaves the rest as the core made it */
  fclose(f);
}
static void state_name(char *path, size_t n, int slot)
{
  if (slot >= 0) snprintf(path, n, "states/slot%d.ss", slot + 1);
  else snprintf(path, n, "states/autosave.ss");
}
static int state_save(int slot)
{
  size_t n = host_state_size();
  char path[340];
  int ok = 0;
  void *buf = n ? malloc(n) : 0;
  FILE *f;
  if (!buf) return 0;
  if (host_state_get(buf, n)) {
    state_name(path, sizeof path, slot);
    f = fopen(path, "wb");
    if (f) { ok = fwrite(buf, 1, n, f) == n; fclose(f); }
  }
  free(buf);
  return ok;
}
static int state_load(int slot)
{
  char path[340];
  size_t n;
  void *buf;
  int ok = 0;
  FILE *f;
  state_name(path, sizeof path, slot);
  f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, 0, SEEK_END);
  n = (size_t)ftell(f);
  fseek(f, 0, SEEK_SET);
  buf = n ? malloc(n) : 0;
  if (buf && fread(buf, 1, n, f) == n) ok = host_state_put(buf, n);
  free(buf);
  fclose(f);
  return ok;
}

/* ---- playing, and its ends ---- */
static void stop_game(void)
{
  if (!game_playing) return;
  sound_want(0);                                            /* the speakers go back to the car */
  battery_save();
  host_unboot();
  game_playing = 0;
  play_path[0] = 0;
  game_rom_name[0] = 0;
}
static void start_game(void)
{
  mkdir("saves", 0);                                        /* already there is no harm */
  mkdir("states", 0);
  if (!host_boot(boot_path)) {
    plat_log("the core cannot play this file");
    snprintf(game_notice, sizeof game_notice, "cannot play this file");
    game_notices++;
    boot_path[0] = 0;
    return;
  }
  sound_set_rate(host_sample_rate());                       /* the core's own rate, which a speedhack game raises */
  sound_start();                                            /* first time only; later calls do nothing */
  sound_want(1);                                            /* and ask the car for its sound, every second from now on */
  set_title(boot_path);
  battery_load();
  strcpy(play_path, boot_path);
  boot_path[0] = 0;
  stick_checked = plat_ms();
  stick_misses = 0;
  game_playing = 1;
}

/* ---- the picture the core last drew ---- */
void game_write_frame(const void *data, int pitch, int width, int height, int rgb565)
{
  unsigned *to = pictures[writing];
  const unsigned char *row = (const unsigned char *)data;
  int w = width > GAME_W ? GAME_W : width, h = height > GAME_H ? GAME_H : height;
  for (int y = 0; y < h; y++) {
    unsigned *line = to + (size_t)y * w;                                 /* tight: the screen uploads the rectangle itself */
    if (pitch <= 0) { memset(line, 0, w * sizeof *line); continue; }
    if (rgb565) {
      const unsigned short *src = (const unsigned short *)(row + (size_t)y * pitch);
      for (int x = 0; x < w; x++) {
        unsigned v = src[x];
        line[x] = (((v >> 11) & 31) << 19) | (((v >> 5) & 63) << 10) | ((v & 31) << 3);   /* 0x00RRGGBB, as Doom had it */
      }
    } else {
      const unsigned *src = (const unsigned *)(row + (size_t)y * pitch);
      for (int x = 0; x < w; x++) line[x] = src[x] & 0xFFFFFFu;
    }
  }
  frame_w = w; frame_h = h;                                              /* published with the ready flag, seen together */
  writing = __atomic_exchange_n(&ready, writing | FRESH, __ATOMIC_ACQ_REL) & 3;
  game_pictures++;
}

const unsigned *game_picture(int *fresh)
{
  *fresh = (__atomic_load_n(&ready, __ATOMIC_ACQUIRE) & FRESH) != 0;
  if (*fresh) showing = __atomic_exchange_n(&ready, showing, __ATOMIC_ACQ_REL) & 3;
  return game_pictures ? pictures[showing] : 0;
}

void game_picture_size(int *w, int *h) { *w = frame_w > 0 ? frame_w : GAME_W; *h = frame_h > 0 ? frame_h : 224; }

/* ---- running it ---- */
void game_place(int p) { place = p; }

static int halted(void) { return place != GAME_FULL; }     /* small or away, the game waits: Doom does the same, */
                                                           /* and the unit should not spend its CPU on an unseen picture */

void game_run(void)
{
  unsigned long long target = 0;
  unsigned seen_at = 0, seen_pics = 0;                      /* the pace line, logged every five seconds */
  unsigned char *sram_was = 0; size_t sram_was_n = 0;       /* the battery only needs writing when it changed */
  (void)lost;
  plat_log("the engine thread is up");
  for (;;) {
    int cmd;
    if (__atomic_exchange_n(&boot_req, 0, __ATOMIC_ACQ_REL)) { stop_game(); start_game(); }
    while (take_command(&cmd)) {
      int slot = (int)CMD_SLOT(cmd);
      switch (cmd & 0xFF) {
      case CMD_MENU:
        if (game_playing) state_save(-1);                   /* the place you were, whatever the game */
        stop_game();
        break;
      case CMD_RESET:
        if (play_path[0]) {
          char again[300];
          strcpy(again, play_path);
          stop_game();
          strcpy(boot_path, again);
          start_game();
        }
        break;
      case CMD_SAVE:
        if (game_playing) say(state_save(slot) ? "saved %d" : "save failed", slot + 1);
        break;
      case CMD_LOAD:
        if (game_playing) say(state_load(slot) ? "loaded %d" : "no save %d", slot + 1);
        break;
      }
    }
    if (!game_playing) { plat_sleep(50); continue; }

    {
      unsigned now = plat_ms();                             /* unsigned maths: fine across the 49.7-day wrap */
      if (now - stick_checked >= 2000) {                    /* the stick gone mid-game: keep what we have, back to the list.
                                                             * Two misses four seconds apart: a slow stick must not eject itself */
        stick_checked = now;
        if (access(play_path, 0)) {
          if (++stick_misses < 2) continue;
          snprintf(game_notice, sizeof game_notice, "the USB stick was removed");
          game_notices++;
          state_save(-1);
          stop_game();
          continue;
        }
        stick_misses = 0;
        {                                                      /* the battery, to its file only when the game touched it:
                                                                writing 128 kB every two seconds would be rude to the card */
          size_t n;
          void *ram = host_sram(&n);
          if (ram && n) {
            if (sram_was_n < n) { free(sram_was); sram_was = malloc(n); sram_was_n = sram_was ? n : 0; }
            if (sram_was && memcmp(sram_was, ram, n)) { memcpy(sram_was, ram, n); battery_save(); }
          }
        }
      }
    }

    if (halted()) {
      state_save(-1);                                       /* the car may cut the power while the tile is away */
      battery_save();
      game_halted = 1;
      sound_want(0);                                        /* away: a waiting game does not owe the car silence-duty... */
      {
        unsigned since = plat_ms();
        while (halted()) plat_sleep(50);
        lost += plat_ms() - since;
      }
      game_halted = 0;
      sound_want(1);                                        /* ...but a playing one wants the speakers again */
      target = 0;
    }

    host_frame();
    {
      unsigned now = plat_ms();                                /* the pace line, every five seconds: what the unit costs per frame */
      if (!seen_at) { seen_at = now; seen_pics = game_pictures; }
      else if (now - seen_at >= 5000) {
        unsigned n = game_pictures - seen_pics;
        char line[96];
        snprintf(line, sizeof line, "engine: %u frames in %u ms, %u.%02u ms each", n, now - seen_at,
                 n ? (now - seen_at) / n : 0, n ? (unsigned)((unsigned long long)(now - seen_at) * 100 / n % 100) : 0);
        plat_log(line);
        seen_at = now; seen_pics = game_pictures;
      }
    }
    if (sound_available()) {
      /* The unit's sound is the clock: run on when it is hungry, wait when it has had enough. */
      while (sound_level() > SOUND_HIGH) plat_sleep(1);
      target = 0;
    } else {                                                /* no sound on this unit: pace on the frame time alone */
      unsigned long long now = (unsigned long long)plat_ms() * 1000;
      unsigned frame_us = (unsigned)(1000000.0 / host_fps() + 0.5);
      if (!target || now > target + 1000ull * frame_us) target = now;
      target += frame_us;
      if (target > now) plat_sleep((unsigned)((target - now + 500) / 1000));
    }
  }
}
