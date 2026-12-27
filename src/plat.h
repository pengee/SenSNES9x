/* plat.h - what the engine's side (libretro world) and the unit's side (Windows CE world) share.
 * Only plain C types, because the two sets of headers do not go together. */
#pragma once
#include <stddef.h>                                        /* wchar_t, for the game list */
#ifdef __cplusplus
extern "C" {
#endif

/* game.c: fceumm on a thread of its own */
#define GAME_W 256
#define GAME_H 240
enum { GAME_HIDDEN, GAME_TILE, GAME_FULL };

/* a NES pad bit, as in RETRO_DEVICE_ID_JOYPAD_* — those exact numbers, since the engine hands the bit
 * index straight to the core as a retro id: B=0, Y=1, SELECT=2, START=3, UP=4, DOWN=5, LEFT=6, RIGHT=7, A=8 */
#define PAD_B 0
#define PAD_SELECT 2
#define PAD_START 3
#define PAD_UP 4
#define PAD_DOWN 5
#define PAD_LEFT 6
#define PAD_RIGHT 7
#define PAD_A 8

/* commands for the engine thread (game_command); save states take their slot in the high byte */
#define CMD_MENU 1               /* battery away, back to the game list */
#define CMD_RESET 2
#define CMD_SAVE 3
#define CMD_LOAD 4
#define CMD_MAKE(c, n) ((int)(c) | ((n) << 8))
#define CMD_SLOT(c) ((unsigned)(c) >> 8)

void game_run(void);                           /* the thread's work; does not return */
void game_boot(const char *path);              /* a ROM to play, as the engine sees it; any thread */
void game_command(int cmd);                    /* CMD_...; the GUI thread */
void game_pad(int bit, int down);              /* PAD_...; the GUI thread */
void game_place(int place);                    /* GAME_...; any thread */
int game_pad_bit(int bit);                     /* the engine thread, through the libretro glue */
const unsigned *game_picture(int *fresh);      /* 256 x 240 x 0x00RRGGBB; the drawing thread only; 0 before the first */
void game_write_frame(const void *data, int pitch, int width, int height, int rgb565);   /* the engine thread */
extern volatile unsigned game_pictures;        /* how many have been drawn */
extern volatile int game_halted;               /* no running, no sound now */
extern volatile int game_playing;              /* a ROM is loaded */
extern char game_rom_name[128];                /* what is playing, without its extension, for the screen */
extern volatile unsigned game_notices;         /* one more each time game_notice changed */
extern char game_notice[128];                  /* a short line for the screen: "saved 2" */

/* sound.c: the engine's sound, a ring between it and the unit's wave output */
int sound_start(void);                                      /* first call opens the output; later ones do nothing */
int sound_push(const short *stereo_frames, int frames);     /* the engine thread */
int sound_available(void);                                  /* 1 once the wave output is running */
int sound_level(void);                                      /* frames waiting in the ring */
void sound_want(int on);                                    /* a game wants the car's speakers: 1 while it plays */
#define SOUND_HIGH 2560                                     /* about 116 ms at WAVE_RATE */

/* plat.c */
unsigned plat_ms(void);
void plat_sleep(unsigned ms);
void plat_log(const char *text);
void plat_failed(void) __attribute__((noreturn));    /* the engine cannot go on: the last line of stderr says why */
extern volatile int plat_has_failed;
extern char plat_last_error[256];

/* screen.c: the picture, drawn with OpenGL ES over what Qt has drawn */
int screen_start(void);                              /* 0: this unit has no usable OpenGL ES library */
void screen_place(int x, int y, int w, int h);       /* in pixels of the window, from its top left; w = 0: nothing */
void screen_draw(void);                              /* on Qt's drawing thread, its context current */

/* wave.c: the unit's sound output */
int wave_start(void (*mix)(short *out, int frames)); /* WAVE_RATE Hz stereo, on a thread of its own; 0: no sound */
void wave_want(int on);                                    /* hold the unit's entertainment output while the car lets us */
#define WAVE_RATE 22050                                     /* the rate the unit has been heard to take (as SensusDoom ships it);
                                                                the core stays at 44100 and sound.c folds two frames into one */

/* romdb.c: the game list on the USB sticks (the unit's side; shell.cpp calls these) */
#define ROM_LIMIT 64
int romdb_scan(void);                                /* searches \UH... for .nes; how many it found */
const wchar_t *romdb_path(int i);                    /* where it is, or 0 */
const char *romdb_title(int i);                      /* a name for the list, or 0 */
#ifdef __cplusplus
}
#endif
