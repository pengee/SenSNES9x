/* sound.c - the core's sound, a ring between the engine thread (which pushes while retro_run runs) and wave.c
 * (which pulls on the unit's own clock). The ring is what makes the sound the clock the game runs to: when it is
 * full the engine thread waits, and the wave output is paced by the unit. */
#include "plat.h"

#define RING_FRAMES 8192                                   /* 371 ms at WAVE_RATE */
#define RING_MASK (RING_FRAMES - 1)
static volatile short ring[RING_FRAMES * 2];               /* interleaved stereo, one writer and one reader */
static volatile unsigned ring_in, ring_out;                /* frame counts; they may run past RING_FRAMES */
static int started, on;

/* The core makes its sound at 44100 (libretro_host.c answers that); the unit's wave output runs at the 22050
 * SensusDoom proved, so two frames become one here - the mean of the pair, which is a low-pass the NES waves
 * do not miss. The odd half of a pair waits in "held" until the next batch. */
static short held[2];
static int held_have;

int sound_push(const short *frames, int n)
{
  int total = n;
  while (n > 0) {
    short fold[2];
    if (!held_have) {
      held[0] = frames[0]; held[1] = frames[1]; held_have = 1;
      frames += 2; n--;
      continue;
    }
    fold[0] = (short)(((int)held[0] + frames[0]) >> 1);
    fold[1] = (short)(((int)held[1] + frames[1]) >> 1);
    frames += 2; n--; held_have = 0;
    if ((int)(ring_in - ring_out) >= RING_FRAMES - 1) break;  /* overrun: drop; the waits should have kept it away */
    {
      int at = (int)(ring_in & RING_MASK) * 2;
      ring[at] = fold[0];
      ring[(at + 1) & (RING_FRAMES * 2 - 1)] = fold[1];
    }
    ring_in++;                                               /* one writer; published once the samples are in */
  }
  return total;
}

int sound_level(void) { return (int)(__atomic_load_n(&ring_in, __ATOMIC_ACQUIRE) - ring_out); }

static void mix(short *out, int frames)
{
  for (int i = 0; i < frames; i++) {
    if (game_halted || ring_out >= ring_in) {              /* nothing waiting: silence, never the last sound twice */
      out[2 * i] = out[2 * i + 1] = 0;
      continue;
    }
    {
      int at = (int)(ring_out & RING_MASK) * 2;
      out[2 * i] = __atomic_load_n((short *)&ring[at], __ATOMIC_RELAXED);
      out[2 * i + 1] = __atomic_load_n((short *)&ring[at + 1], __ATOMIC_RELAXED);
    }
    ring_out++;                                            /* one reader; the producer only reads this to see space */
  }
}

int sound_available(void) { return on; }

void sound_want(int on) { wave_want(on); }                     /* the car gives its speakers to whoever wants them */

int sound_start(void)
{
  if (started) return on;
  started = 1;
  on = wave_start(mix);
  return on;
}
