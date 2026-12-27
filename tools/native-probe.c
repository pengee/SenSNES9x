/* native-probe.c - the same engine, on the PC, with the barest libretro host there is: does the test ROM run?
 * Dumps two frames to .ppm and prints what the core says about its save RAM. See native-probe.py, which builds it. */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <libretro.h>
#include "fceu.h"     /* the core's own globals, to see what it made of the ROM - diagnostics only */
#include "cart.h"
#include "ines.h"
#include "x6502.h"
#include <signal.h>

static void segv(int sig, void *info, void *uc)          /* mingw passes the CONTEXT third; Rip lives at +0xF8 */
{
  (void)sig; (void)info;
  fprintf(stderr, "SEGV: 6502 PC=%04x, rip=%llx\n", (unsigned)X.PC,
          uc ? *(unsigned long long *)((char *)uc + 0xF8) : 0);
  fflush(stderr);
  _exit(9);
}

extern CartInfo iNESCart;

static retro_environment_t g_env;
static unsigned fmt = RETRO_PIXEL_FORMAT_XRGB8888;
static int held, frames, audio_bytes;

static void env_set_pixel_format(const enum retro_pixel_format *f) { fmt = *f; }

static void log_message(enum retro_log_level level, const char *fmt, ...)
{
  va_list ap;
  (void)level;
  va_start(ap, fmt);
  fputs("[core] ", stderr);
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
  va_end(ap);
}

static bool environment(unsigned cmd, void *data)
{
  fprintf(stderr, "[env] %u\n", cmd);
  switch (cmd) {
  case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: env_set_pixel_format(data); return true;
  case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
  case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: { static const char *d = "."; *(const char **)data = d; return true; }
  case RETRO_ENVIRONMENT_SET_GEOMETRY:
  case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
  case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
  case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
  case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL: return true;
  case RETRO_ENVIRONMENT_SET_MESSAGE:
    if (data) fprintf(stderr, "[core] %s\n", (const char *)((struct retro_message *)data)->msg);
    return true;
  case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
    struct retro_log_callback *lc = data;
    lc->log = log_message;
    return true;
  }
  default: return false;
  }
}

static void put(FILE *f, unsigned v)
{
  int r, g, b;
  if (fmt == RETRO_PIXEL_FORMAT_RGB565) {
    r = ((v >> 11) & 31) * 255 / 31; g = ((v >> 5) & 63) * 255 / 63; b = (v & 31) * 255 / 31;
  } else { b = v & 255; g = (v >> 8) & 255; r = (v >> 16) & 255; }
  fputc(r, f); fputc(g, f); fputc(b, f);
}

static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
  char name[64];
  FILE *f;
  frames++;
  if (!data || (frames != 10 && frames != 240)) return;
  sprintf(name, "frame%d.ppm", frames);
  f = fopen(name, "wb");
  fprintf(f, "P6\n%u %u\n255\n", w, h);
  for (unsigned y = 0; y < h; y++)
    for (unsigned x = 0; x < w; x++) {
      unsigned v = 0;
      memcpy(&v, (const unsigned char *)data + y * pitch + x * (fmt == RETRO_PIXEL_FORMAT_RGB565 ? 2 : 4),
             fmt == RETRO_PIXEL_FORMAT_RGB565 ? 2 : 4);
      put(f, v);
    }
  fclose(f);
  {
    unsigned first = 0;
    memcpy(&first, data, fmt == RETRO_PIXEL_FORMAT_RGB565 ? 2 : 4);
    printf("frame %u: format %u, %ux%u, first pixel %08x\n", frames, (unsigned)fmt, w, h, first);
  }
}

static uint64_t audio_batch(const int16_t *samples, size_t frames_count) { audio_bytes += (int)(frames_count * 4); return frames_count; }
static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
  if (port == 0 && device == RETRO_DEVICE_JOYPAD && index == 0 && id < 16) return (held >> id) & 1;
  return 0;
}

int main(int argc, char **argv)
{
  struct retro_game_info gi;
  struct retro_system_av_info av;
  uint8_t *sram;
  size_t n;
  int i;
  if (argc < 2) { fprintf(stderr, "use: native-probe <rom>\n"); return 2; }
  setbuf(stdout, NULL);
  signal(SIGSEGV, (void (*)(int))segv);
  puts("start");
  retro_set_environment(environment);
  retro_set_video_refresh(video);
  retro_set_audio_sample_batch(audio_batch);
  retro_set_input_state(input_state);
  retro_init();
  memset(&gi, 0, sizeof gi);
  gi.path = argv[1];
  printf("load: %d\n", (int)retro_load_game(&gi));
  retro_get_system_av_info(&av);
  printf("av: %ux%u fps %.3f; audio %u Hz\n", av.geometry.base_width, av.geometry.base_height,
         av.timing.fps, (unsigned)av.timing.sample_rate);
  n = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
  sram = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
  printf("save ram: %u bytes at %p\n", (unsigned)n, (void *)sram);
  printf("head: type %02x type2 %02x prgram %02x, sizes %u/%u, addr %p sizeof %u\n", head.ROM_type, head.ROM_type2,
         head.PRGRAM_size, head.ROM_size, head.VROM_size, (void *)&head, (unsigned)sizeof head);
  printf("cart: mapper %d battery %d iNES2 %d SaveGame %p len %u\n", iNESCart.mapper, iNESCart.battery,
         iNESCart.iNES2, (void *)iNESCart.SaveGame[0], (unsigned)iNESCart.SaveGameLen[0]);
  printf("ROM at %p: bank0 %02x%02x%02x bank1 %02x%02x%02x vectors %02x %02x %02x %02x %02x %02x\n", (void *)ROM,
         ROM[0], ROM[1], ROM[2], ROM[0x4000], ROM[0x4001], ROM[0x4002], ROM[0x7FFA], ROM[0x7FFB], ROM[0x7FFC],
         ROM[0x7FFD], ROM[0x7FFE], ROM[0x7FFF]);
  printf("page C000 = %p, C000 bytes: %02x %02x\n", (void *)Page[24][0xC000], Page[24][0xC000], Page[24][0xC001]);
  for (i = 0; i < 120; i++) { if (i % 30 == 0) printf("run %d\n", i); retro_run(); }
  printf("after 120 frames: sram[0..1] = %02x %02x, audio %d bytes\n", n ? sram[0] : 0, n ? sram[1] : 0, audio_bytes);
  held = 1 << RETRO_DEVICE_ID_JOYPAD_START;             /* hold START: the ROM alternates red and white */
  for (i = 0; i < 120; i++) { retro_run(); held |= 1 << RETRO_DEVICE_ID_JOYPAD_START; }
  printf("after 240 (START held): sram[0..1] = %02x %02x\n", n ? sram[0] : 0, n ? sram[1] : 0);
  return 0;
}
