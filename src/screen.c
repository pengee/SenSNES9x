/* screen.c - the game's picture as an OpenGL ES 2 texture, drawn over Qt's own drawing.
 *
 * It runs inside Qt's afterRendering signal, with Qt's context current, and leaves every setting as it was. The
 * functions are looked up in the library that the unit's Qt itself uses. None that takes a float is called: the
 * unit's libraries want those in other registers than this compiler puts them. */
#include <ihu/ihu.h>
#include "plat.h"

enum {
  TRIANGLE_STRIP = 5, UNSIGNED_BYTE = 0x1401, FLOAT = 0x1406, RGBA = 0x1908, TEXTURE_2D = 0x0DE1, LINEAR = 0x2601, CLAMP = 0x812F,
  MAG = 0x2800, MIN = 0x2801, WRAP_S = 0x2802, WRAP_T = 0x2803, BLEND = 0x0BE2, DEPTH = 0x0B71, SCISSOR = 0x0C11, CULL = 0x0B44,
  STENCIL = 0x0B90, VIEWPORT = 0x0BA2, PROGRAM = 0x8B8D, ARRAY_BUFFER = 0x8892, ARRAY_BINDING = 0x8894, TEXTURE0 = 0x84C0,
  ACTIVE = 0x84E0, TEX_BINDING = 0x8069, ATTRIB_ENABLED = 0x8622, FRAGMENT = 0x8B30, VERTEX = 0x8B31, COMPILED = 0x8B81, LINKED = 0x8B82,
  ALIGNMENT = 0x0CF5
};

#define GL(X) \
  X(unsigned, CreateShader, (unsigned)) X(void, ShaderSource, (unsigned, int, const char *const *, const int *)) \
  X(void, CompileShader, (unsigned)) X(void, GetShaderiv, (unsigned, unsigned, int *)) X(void, GetShaderInfoLog, (unsigned, int, int *, char *)) \
  X(unsigned, CreateProgram, (void)) X(void, AttachShader, (unsigned, unsigned)) X(void, BindAttribLocation, (unsigned, unsigned, const char *)) \
  X(void, LinkProgram, (unsigned)) X(void, GetProgramiv, (unsigned, unsigned, int *)) X(void, UseProgram, (unsigned)) \
  X(int, GetUniformLocation, (unsigned, const char *)) X(void, Uniform1i, (int, int)) X(void, Uniform2fv, (int, int, const float *)) \
  X(void, GenTextures, (int, unsigned *)) X(void, BindTexture, (unsigned, unsigned)) X(void, ActiveTexture, (unsigned)) \
  X(void, TexParameteri, (unsigned, unsigned, int)) X(void, PixelStorei, (unsigned, int)) \
  X(void, TexImage2D, (unsigned, int, int, int, int, int, unsigned, unsigned, const void *)) \
  X(void, TexSubImage2D, (unsigned, int, int, int, int, int, unsigned, unsigned, const void *)) \
  X(void, Viewport, (int, int, int, int)) X(void, GetIntegerv, (unsigned, int *)) X(unsigned char, IsEnabled, (unsigned)) \
  X(void, Enable, (unsigned)) X(void, Disable, (unsigned)) X(void, BindBuffer, (unsigned, unsigned)) \
  X(void, GetVertexAttribiv, (unsigned, unsigned, int *)) X(void, EnableVertexAttribArray, (unsigned)) X(void, DisableVertexAttribArray, (unsigned)) \
  X(void, VertexAttribPointer, (unsigned, int, unsigned, unsigned char, int, const void *)) X(void, DrawArrays, (unsigned, int, int)) \
  X(unsigned, GetError, (void))
#define X(ret, name, args) static ret (*gl##name) args;
GL(X)
#undef X

static volatile int px, py, pw, ph;
static int state;                                      /* 0 not set up, 1 ready, -1 it cannot be done */
static unsigned program, texture;
static int scale_at, size_at;

int screen_start(void)
{
  HANDLE dll = LoadLibraryW(L"libGLESv2.dll");
  if (!dll) { ihu_log(L"[screen] libGLESv2.dll cannot be loaded, error %u", GetLastError()); return 0; }
#define X(ret, name, args) if (!(gl##name = GetProcAddressW(dll, L"gl" L## #name))) { ihu_log(L"[screen] no gl%s", L## #name); return 0; }
  GL(X)
#undef X
  return 1;
}

void screen_place(int x, int y, int w, int h) { pw = 0; px = x; py = y; ph = h; pw = w; }

/* bends the picture only at the seams between its pixels: 256 columns on 748 would else be uneven or blurred */
static const char vertex_text[] =
  "attribute highp vec2 p; varying highp vec2 v;"
  "void main() { v = vec2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5); gl_Position = vec4(p, 0.0, 1.0); }";
/* A picture-texel coordinate goes back to a texture coordinate by dividing by the size the texture was ALLOCATED at
 * (GAME_W x GAME_H, see set_up), not by the size of this frame's picture. The picture fills the texture's top-left
 * fw x fh block and the rest of the allocation is never written, which reads back white on the unit's PowerVR.
 * Dividing by the picture size showed the whole picture squeezed into the upper-left fw/GAME_W by fh/GAME_H of the
 * quad - about a quarter for a 256x224 frame - with white behind it; only the car can see this, the harness never
 * rasterises. at is clamped to the texel centres so a screen edge taps the centre of the outer texel and never the
 * unwritten texel just past it, and the seam band r cannot go negative when a frame is drawn smaller than native
 * (a shrinking screen has no seams to bend, and clamp() with min over max is undefined in GLSL). The two numbers
 * are the allocation, spelled straight out of plat.h. */
#define SCREEN_STR(x) #x
#define SCREEN_GLSL(x) SCREEN_STR(x) ".0"
static const char fragment_text[] =                                /* the size of the picture is a uniform now: the SNES one changes with the mode */
  "uniform sampler2D t; uniform highp vec2 s; uniform highp vec2 size; varying highp vec2 v;"
  "void main() {"
  "  highp vec2 at = clamp(v * size, vec2(0.5), size - vec2(0.5)); highp vec2 d = fract(at) - 0.5; highp vec2 r = max(0.5 - 0.5 / s, 0.0);"
  "  highp vec2 f = (d - clamp(d, -r, r)) * s + 0.5;"
  "  gl_FragColor = vec4(texture2D(t, (floor(at) + f) / vec2(" SCREEN_GLSL(GAME_W) ", " SCREEN_GLSL(GAME_H) ")).bgr, 1.0);"
  "}";

static unsigned shader(unsigned kind, const char *text)
{
  static char why[256];
  int ok = 0;
  unsigned s = glCreateShader(kind);
  glShaderSource(s, 1, &text, 0);
  glCompileShader(s);
  glGetShaderiv(s, COMPILED, &ok);
  if (!ok) { glGetShaderInfoLog(s, sizeof why, 0, why); plat_log(why); }
  return ok ? s : 0;
}

static int set_up(void)
{
  int ok = 0;
  unsigned v = shader(VERTEX, vertex_text), f = shader(FRAGMENT, fragment_text);
  if (!v || !f) { ihu_log(L"[screen] a shader does not compile"); return -1; }
  program = glCreateProgram();
  glAttachShader(program, v);
  glAttachShader(program, f);
  glBindAttribLocation(program, 0, "p");
  glLinkProgram(program);
  glGetProgramiv(program, LINKED, &ok);
  if (!ok) { ihu_log(L"[screen] the shaders do not link"); return -1; }
  scale_at = glGetUniformLocation(program, "s");
  size_at = glGetUniformLocation(program, "size");
  glUseProgram(program);
  glUniform1i(glGetUniformLocation(program, "t"), 0);
  glGenTextures(1, &texture);
  glBindTexture(TEXTURE_2D, texture);
  glTexParameteri(TEXTURE_2D, MIN, LINEAR);
  glTexParameteri(TEXTURE_2D, MAG, LINEAR);
  glTexParameteri(TEXTURE_2D, WRAP_S, CLAMP);
  glTexParameteri(TEXTURE_2D, WRAP_T, CLAMP);
  glTexImage2D(TEXTURE_2D, 0, RGBA, GAME_W, GAME_H, 0, RGBA, UNSIGNED_BYTE, 0);   /* the biggest picture, so sizes can change mid-game */
  ihu_log(L"[screen] set up, OpenGL error %u", glGetError());
  return 1;
}

void screen_draw(void)
{
  static const float corners[] = { -1, -1, 1, -1, -1, 1, 1, 1 };
  static const unsigned switches[] = { BLEND, DEPTH, SCISSOR, CULL, STENCIL };
  int fresh, w = pw, h = ph, view[4], prog, buffer, unit, bound, attrib, align;
  unsigned char on[5];
  if (state < 0 || w <= 0 || h <= 0) return;
  if (!game_playing) return;                               /* MENU away: the last picture must not sit over the list -
                                                              game_picture hands out the same one forever otherwise */
  const unsigned *picture = game_picture(&fresh);
  if (!picture) return;

  glGetIntegerv(VIEWPORT, view);
  glGetIntegerv(PROGRAM, &prog);
  glGetIntegerv(ARRAY_BINDING, &buffer);
  glGetIntegerv(ACTIVE, &unit);
  glGetIntegerv(ALIGNMENT, &align);
  glActiveTexture(TEXTURE0);
  glGetIntegerv(TEX_BINDING, &bound);
  glGetVertexAttribiv(0, ATTRIB_ENABLED, &attrib);
  for (int i = 0; i < 5; i++) if ((on[i] = glIsEnabled(switches[i]))) glDisable(switches[i]);

  int first = !state;
  if (first) state = set_up();
  if (state > 0) {
    int fw, fh;
    game_picture_size(&fw, &fh);                             /* tight rows of fw; the rectangle to show, not the whole staging */
    float scale[2] = { (float)w / fw, (float)h / fh };
    float size[2] = { (float)fw, (float)fh };
    glUseProgram(program);
    glUniform2fv(scale_at, 1, scale);
    glUniform2fv(size_at, 1, size);
    glBindTexture(TEXTURE_2D, texture);
    if (fresh || first) {
      glPixelStorei(ALIGNMENT, 4);
      glTexSubImage2D(TEXTURE_2D, 0, 0, 0, fw, fh, RGBA, UNSIGNED_BYTE, picture);
    }
    glViewport(px, view[3] - py - h, w, h);            /* OpenGL counts from the bottom */
    glBindBuffer(ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, FLOAT, 0, 0, corners);
    glDrawArrays(TRIANGLE_STRIP, 0, 4);
    if (first) ihu_log(L"[screen] first picture drawn, window %dx%d, OpenGL error %u", view[2], view[3], glGetError());
  }

  if (!attrib) glDisableVertexAttribArray(0);
  for (int i = 0; i < 5; i++) if (on[i]) glEnable(switches[i]);
  glPixelStorei(ALIGNMENT, align);
  glBindTexture(TEXTURE_2D, (unsigned)bound);
  glActiveTexture((unsigned)unit);
  glBindBuffer(ARRAY_BUFFER, (unsigned)buffer);
  glUseProgram((unsigned)prog);
  glViewport(view[0], view[1], view[2], view[3]);
}
