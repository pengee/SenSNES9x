/* libretro_host.c - what snes9x2010 asks of a frontend, kept as small as the head unit allows.
 *
 * The core is engine/snes9x2010 (libretro-snes9x2010). It hands its pictures, sound and questions to us through
 * the six callbacks below; we ask it for frames with retro_run, one per screen. The core will not open the game
 * file itself - host_boot reads it and passes the bytes behind game->data, which its wrapper feeds to the core's
 * own loader (the VFS offer is declined). Its core options all answer with the core's own defaults: 4:3, no
 * NTSC filter, no frameskip - which is what this screen wants; answering GET_VARIABLE with nothing is what lets
 * those defaults stand. */
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libretro.h>
#include "plat.h"

static unsigned pixfmt = 1;                                /* what the core last asked the picture to be: XRGB8888, the
                                                              default of 0RGB1555 until it says otherwise - and this
                                                              core says, once, in retro_init (so: not again per boot) */
static struct retro_system_av_info av;
static unsigned sample_rate = 32040;                       /* the SPC rate; a speedhack game raises it via AV info */

static void cb_log(enum retro_log_level level, const char *fmt, ...)
{
  char line[512];
  va_list ap;
  (void)level;
  __builtin_va_start(ap, fmt);
  vsnprintf(line, sizeof line, fmt, ap);
  __builtin_va_end(ap);
  plat_log(line);
}

static void cb_message(const char *text)
{
  plat_log(text);
  memcpy(game_notice, text, sizeof game_notice - 1);
  game_notice[sizeof game_notice - 1] = 0;
  game_notices++;
}

static bool cb_environment(unsigned cmd, void *data)
{
  switch (cmd) {
  case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
    enum retro_pixel_format f = *(const enum retro_pixel_format *)data;
    if (f == RETRO_PIXEL_FORMAT_XRGB8888 || f == RETRO_PIXEL_FORMAT_RGB565) { pixfmt = (unsigned)f; return true; }
    return false; }
  case RETRO_ENVIRONMENT_SET_GEOMETRY:
  case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
    av = *(const struct retro_system_av_info *)data;       /* the SNES re-sends these when a game changes mode */
    if (av.timing.sample_rate > 1000.0) sample_rate = (unsigned)(av.timing.sample_rate + 0.5);
    return true;
  case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
  case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
    *(const char **)data = "data";                         /* the libc shim puts it in the app's data folder */
    return true;
  case RETRO_ENVIRONMENT_GET_LANGUAGE:
    *(unsigned *)data = 1;                                 /* retro_language: English */
    return true;
  case RETRO_ENVIRONMENT_GET_VARIABLE:
    return false;                                          /* every snes9x_2010_* option keeps its default: 4:3, no filter */
  case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
    ((struct retro_log_callback *)data)->log = cb_log;
    return true;
  case RETRO_ENVIRONMENT_SET_MESSAGE:
    cb_message(((const struct retro_message *)data)->msg);
    return true;
  case RETRO_ENVIRONMENT_SET_MESSAGE_EXT:
    cb_message(((const struct retro_message_ext *)data)->msg);
    return true;
  case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
  case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
  case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
  case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:
  case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
  case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:
  case RETRO_ENVIRONMENT_SET_VARIABLE:
  case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:
  case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY:
  case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_UPDATE_DISPLAY_CALLBACK:
    return true;                                           /* nothing of it concerns a screen with its own buttons */
  default:
    return false;                                          /* GET_INPUT_BITMASKS, GET_VARIABLE_UPDATE, the framebuffer
                                                              and AV-enable questions, the audio-status offers: declined,
                                                              and the core does it the ordinary way */
  }
}

static void cb_video(const void *data, unsigned width, unsigned height, size_t pitch)
{
  if (!data) return;                                       /* a repeated frame: the screen already shows it */
  game_write_frame(data, (int)pitch, (int)width, (int)height, pixfmt == 2 /* RGB565 */);
}

static size_t cb_audio_batch(const int16_t *data, size_t samples)
{
  sound_push((const short *)data, (int)samples);
  return samples;                                          /* what we did not keep, we keep quiet about */
}

static void cb_audio_sample(int16_t left, int16_t right)
{
  short frame[2] = { left, right };
  sound_push(frame, 1);
}

static void cb_input_poll(void) {}

static int16_t cb_input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
  if (port == 0 && device == RETRO_DEVICE_JOYPAD && index == 0 && id < 16)
    return game_pad_bit((int)id);
  return 0;
}

/* ---- the way in: the core's own entry points, declared by libretro.h ---- */

int host_boot(const char *path)
{
  static int wired;
  static unsigned char *image;                             /* snes9x2010 will not open the file itself: its wrapper
                                                              hands the buffer behind game->data to the core's loader.
                                                              The image stays until the next boot overwrites it. */
  struct retro_game_info gi;
  FILE *f;
  long n;
  if (!wired) {
    retro_set_environment(cb_environment);
    retro_set_video_refresh(cb_video);
    retro_set_audio_sample(cb_audio_sample);
    retro_set_audio_sample_batch(cb_audio_batch);
    retro_set_input_poll(cb_input_poll);
    retro_set_input_state(cb_input_state);
    retro_init();
    wired = 1;
  }
  f = fopen(path, "rb");
  if (!f) { plat_log("the game cannot be opened"); return 0; }
  fseek(f, 0, SEEK_END);
  n = ftell(f);
  fseek(f, 0, SEEK_SET);
  free(image);
  image = n > 0 && n <= 6 * 1024 * 1024 ? malloc((size_t)n) : 0;
  if (!image || fread(image, 1, (size_t)n, f) != (size_t)n) { fclose(f); image = 0; plat_log("the game cannot be read"); return 0; }
  fclose(f);
  memset(&gi, 0, sizeof gi);
  gi.path = path;                                          /* the name for the core's own use */
  gi.data = image;
  gi.size = (size_t)n;
  if (!retro_load_game(&gi)) return 0;
  /* What RetroArch always does after a load, and what the core waits for before it polls any pad:
   * without these the pads stay NONE and the game never feels a finger. */
  retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
  retro_set_controller_port_device(1, RETRO_DEVICE_JOYPAD);
  retro_get_system_av_info(&av);
  if (av.timing.sample_rate > 1000.0) sample_rate = (unsigned)(av.timing.sample_rate + 0.5);
  plat_log("the core is up");
  return 1;
}

void host_unboot(void) { retro_unload_game(); }

void host_frame(void) { retro_run(); }

double host_fps(void)
{
  double f = av.timing.fps;
  return f > 10.0 && f < 400.0 ? f : 60.0988;              /* PAL games report their 50 here, and are paced by it */
}

unsigned host_sample_rate(void) { return sample_rate; }    /* 32040, or a speedhack game's raised rate */

size_t host_state_size(void) { return retro_serialize_size(); }
int host_state_get(void *buf, size_t n) { return retro_serialize(buf, n) ? 1 : 0; }
int host_state_put(const void *buf, size_t n) { return retro_unserialize(buf, n) ? 1 : 0; }

void *host_sram(size_t *n)
{
  *n = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
  return retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
}
