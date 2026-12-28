/* sound.c - the core's sound, a ring between the engine thread (which pushes while retro_run runs) and wave.c
 * (which pulls on the unit's own clock). The ring is what makes the sound the clock the game runs to: when it is
 * full the engine thread waits, and the wave output is paced by the unit.
 *
 * The ring keeps the core's own rate (32040, or a speedhack game's multiple of it - libretro_host reads it from the
 * AV info and says it through sound_set_rate). The reader folds it to the unit's WAVE_RATE linearly: a straight
 * step through the ring in 16.16 input frames, so the pitch is right whatever the pair of rates happens to be. */
#include "plat.h"

#define RING_FRAMES 8192                                   /* 256 ms at the core's rate */
#define RING_MASK (RING_FRAMES - 1)
static volatile short ring[RING_FRAMES * 2];               /* interleaved stereo, one writer and one reader */
static volatile unsigned ring_in, ring_out;                /* frame counts; they may run past RING_FRAMES */
static int started, on;
static volatile unsigned in_rate = 32040;                  /* the rate being pushed, until the core says better */

void sound_set_rate(unsigned hz)
{
  in_rate = hz >= 8000 && hz <= 96000 ? hz : 32000;
}

int sound_push(const short *frames, int n)
{
  int total = n;
  while (n > 0) {
    if ((int)(ring_in - ring_out) >= RING_FRAMES - 1) break;  /* overrun: drop; the waits should have kept it away */
    {
      int at = (int)(ring_in & RING_MASK) * 2;
      ring[at] = frames[0];
      ring[(at + 1) & (RING_FRAMES * 2 - 1)] = frames[1];
    }
    frames += 2; n--;
    ring_in++;                                               /* one writer; published once the samples are in */
  }
  return total;
}

int sound_level(void) { return (int)(__atomic_load_n(&ring_in, __ATOMIC_ACQUIRE) - ring_out); }

static void mix(short *out, int frames)
{
  static unsigned long long rpos;                          /* 16.16 input frames since ring_out */
  unsigned step = (unsigned)(((unsigned long long)in_rate << 16) / WAVE_RATE + 1);
  for (int i = 0; i < frames; i++) {
    int level = (int)(__atomic_load_n(&ring_in, __ATOMIC_ACQUIRE) - ring_out);
    if (game_halted) { rpos = 0; out[2 * i] = out[2 * i + 1] = 0; continue; }
    {
      int idx = (int)(rpos >> 16), frac = (int)(rpos & 0xFFFF);
      if (idx >= level) {                                  /* nothing new to read here: silence, never the last sound twice */
        out[2 * i] = out[2 * i + 1] = 0;
        continue;                                          /* rpos waits: the ring may fill before the next step */
      }
      {
        int at = (int)((ring_out + (unsigned)idx) & RING_MASK) * 2;
        int at2 = (int)((ring_out + (unsigned)idx + 1) & RING_MASK) * 2;
        int a0 = __atomic_load_n((short *)&ring[at], __ATOMIC_RELAXED), a1 = __atomic_load_n((short *)&ring[at + 1], __ATOMIC_RELAXED);
        int b0 = idx + 1 < level ? __atomic_load_n((short *)&ring[at2], __ATOMIC_RELAXED) : a0;
        int b1 = idx + 1 < level ? __atomic_load_n((short *)&ring[at2 + 1], __ATOMIC_RELAXED) : a1;
        out[2 * i] = (short)((a0 * (65536 - frac) + b0 * frac) >> 16);
        out[2 * i + 1] = (short)((a1 * (65536 - frac) + b1 * frac) >> 16);
      }
    }
    rpos += step;
  }
  {
    unsigned long long used = rpos >> 16;                  /* whole input frames the reader has walked over */
    rpos &= 0xFFFF;
    ring_out += (unsigned)used;                            /* one reader; the producer only reads this to see space */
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
