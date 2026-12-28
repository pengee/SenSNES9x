/* sound-harness.c - the rig for tests/sound-math.py. Compiled with src/sound.c and the two stubs below,
 * it is fed the way wave.c feeds it: the tone comes in as the engine thread would push it, and the mix
 * callback is called as the unit's clock calls it. What the reader heard goes to stdout; the Python
 * decides whether that is the tone that went in.
 *
 *   soundmath pitch <in rate> <freq> <seconds>     pace producer and reader against each other
 *   soundmath fallback [freq] [seconds]            sound_set_rate gets a nonsense rate first: it must fall back
 *   soundmath halt                                 the same, with the game halted: silence, and nothing consumed
 *   soundmath underrun                             100 frames in, 300 asked for: what there was, then silence
 */
#include "plat.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

volatile int game_halted;

static void (*mix)(short *out, int frames);

int wave_start(void (*m)(short *out, int frames)) { mix = m; return 1; }
void wave_want(int on) { (void)on; }

#define TAU 6.283185307179586
static short chunk_buf[2 * 512];

static void push_sine(unsigned rate, double freq, long first, int frames)
{
  for (int i = 0; i < frames; i++) {
    short v = (short)(20000.0 * sin(TAU * freq * (double)(first + i) / (double)rate));
    chunk_buf[2 * i] = v;
    chunk_buf[2 * i + 1] = v;
  }
  if (sound_push(chunk_buf, frames) != frames) { puts("the ring lost a chunk it had room for"); exit(2); }
}

int main(int argc, char **argv)
{
  const char *which = argc > 1 ? argv[1] : "pitch";
  unsigned in = 32040;
  double freq = 440.0, secs = 1.0;

  sound_start();
  if (!strcmp(which, "halt")) {
    short out[2 * 300];
    sound_set_rate(in);
    game_halted = 1;
    push_sine(in, freq, 0, 512);
    mix(out, 300);
    int loudest = 0;
    for (int i = 0; i < 600; i++) { int a = out[i] < 0 ? -out[i] : out[i]; if (a > loudest) loudest = a; }
    printf("peak %d level %d\n", loudest, sound_level());
    return 0;
  }
  if (!strcmp(which, "underrun")) {
    short out[2 * 300];
    sound_set_rate(in);
    push_sine(in, freq, 0, 100);                   /* three milliseconds: the reader always asks for more */
    mix(out, 300);
    int nz = 0, last = 0;
    for (int i = 0; i < 300; i++) if (out[2 * i]) { nz++; last = i + 1; }
    printf("heard %d last %d level %d\n", nz, last, sound_level());
    return 0;
  }
  if (!strcmp(which, "fallback")) {
    in = WAVE_RATE;                                /* what sound_set_rate must fall back to; the tone is made at it */
    if (argc > 2) freq = atof(argv[2]);
    if (argc > 3) secs = atof(argv[3]);
    sound_set_rate(999999999u);
  } else if (argc > 2) {
    in = (unsigned)strtoul(argv[2], 0, 10);
    freq = atof(argv[3]);
    secs = atof(argv[4]);
    sound_set_rate(in);
  }
  {                                              /* the pitch cases: the game's pace in, the unit's pace out */
    short out[2 * 512];
    long produced = (long)(in * secs), made = 0, want = (long)(WAVE_RATE * secs), got = 0;
    while (got < want) {
      if (made < produced) {
        int n = produced - made > 512 ? 512 : (int)(produced - made);
        push_sine(in, freq, made, n);
        made += n;
      }
      int ask = (int)((double)512 * WAVE_RATE / in);
      if (ask > want - got) ask = (int)(want - got);
      mix(out, ask);
      for (int i = 0; i < ask; i++) printf("%d ", out[2 * i]);
      got += ask;
    }
    printf("\nlevel %d\n", sound_level());
  }
  return 0;
}
