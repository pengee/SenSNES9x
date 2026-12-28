/* libc.c - the part of the C library that the engine uses, on top of Windows CE. A file name without a leading
 * slash is in the app's data folder, "\HDD3\Qt\0x000000D1\data\"; slashes may be of either kind. */
#include <ihu/ihu.h>
#include "plat.h"

/* the types below mirror ihu/libc/{math,time,dirent}.h, which the engine side includes:
   this file is on the unit's side and does not search that folder */
#define HUGE_VAL (1.0 / 0.0)
#define NAN (0.0f / 0.0f)
typedef long time_t;
typedef long clock_t;
typedef long off_t;
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
struct timespec { time_t tv_sec; long tv_nsec; };
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; };
struct dirent { char d_name[260]; };
typedef struct ihu_dir DIR;
typedef int ssize_t;
struct stat { unsigned st_mode; long long st_size; long st_blksize; long st_mtime; };
char *strchr(const char *s, int c);
long strtol(const char *s, char **end, int base);

typedef __builtin_va_list va_list;
#define va_start __builtin_va_start
#define va_end __builtin_va_end
#define va_arg __builtin_va_arg
#define va_copy __builtin_va_copy
#define EOF (-1)

extern wchar_t g_base[260];
int errno;

/* ---- characters and strings ---- */
int toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
int tolower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
int isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }
int isprint(int c) { return c >= 32 && c < 127; }
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isalpha(int c) { c = tolower(c); return c >= 'a' && c <= 'z'; }
int isalnum(int c) { return isdigit(c) || isalpha(c); }
int isxdigit(int c) { return isdigit(c) || (tolower(c) >= 'a' && tolower(c) <= 'f'); }
int isupper(int c) { return c >= 'A' && c <= 'Z'; }
int islower(int c) { return c >= 'a' && c <= 'z'; }
int ispunct(int c) { return c > 32 && c < 127 && !isalnum(c); }
int iscntrl(int c) { return (c >= 0 && c < 32) || c == 127; }

void *memchr(const void *s, int c, size_t n)      /* memcmp and memmove come from the crt (ihu/openihu/crt/crt0.c) */
{
  const unsigned char *p = s;
  for (; n; n--, p++) if (*p == (unsigned char)c) return (void *)p;
  return 0;
}
size_t strspn(const char *s, const char *set)
{
  const char *p = s;
  for (; *p; p++) if (!strchr(set, *p)) break;
  return (size_t)(p - s);
}
size_t strcspn(const char *s, const char *set)
{
  const char *p = s;
  for (; *p; p++) if (strchr(set, *p)) break;
  return (size_t)(p - s);
}
static char *tok_save;
char *strtok(char *s, const char *set)
{
  if (s) tok_save = s;
  if (!tok_save) return 0;
  tok_save += strspn(tok_save, set);
  if (!*tok_save) { tok_save = 0; return 0; }
  char *r = tok_save;
  tok_save += strcspn(tok_save, set);
  if (*tok_save) *tok_save++ = 0;
  return r;
}
char *strerror(int err) { (void)err; return "error"; }

int strncmp(const char *a, const char *b, size_t n)
{
  for (; n; n--, a++, b++) {
    if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
    if (!*a) break;
  }
  return 0;
}
int strcmp(const char *a, const char *b) { return strncmp(a, b, 0xFFFFFFFFu); }
int strncasecmp(const char *a, const char *b, size_t n)
{
  for (; n; n--, a++, b++) {
    int x = tolower((unsigned char)*a), y = tolower((unsigned char)*b);
    if (x != y) return x - y;
    if (!x) break;
  }
  return 0;
}
int strcasecmp(const char *a, const char *b) { return strncasecmp(a, b, 0xFFFFFFFFu); }
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }
char *strncpy(char *d, const char *s, size_t n)
{
  size_t i = 0;
  for (; i < n && s[i]; i++) d[i] = s[i];
  for (; i < n; i++) d[i] = 0;
  return d;
}
char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
char *strchr(const char *s, int c)
{
  for (;; s++) {
    if (*s == (char)c) return (char *)s;
    if (!*s) return 0;
  }
}
char *strrchr(const char *s, int c)
{
  const char *r = 0;
  for (;; s++) {
    if (*s == (char)c) r = s;
    if (!*s) return (char *)r;
  }
}
char *strstr(const char *s, const char *what)
{
  size_t n = strlen(what);
  if (!n) return (char *)s;
  for (; *s; s++) if (!strncmp(s, what, n)) return (char *)s;
  return 0;
}

/* ---- memory: each block has its size in front ---- */
void *malloc(size_t n)
{
  unsigned *p = n < 0x7FFFFFF0u ? ihu_alloc(n + 8) : 0;
  if (!p) return 0;
  p[0] = n;
  return p + 2;
}
void free(void *p)
{
  if (!p) return;
  if (((void **)p)[-2] == (void *)0xA1CEA501u) ihu_free((unsigned *)((void **)p)[-1] - 8);   /* born of posix_memalign below */
  else ihu_free((unsigned *)p - 2);
}
void *calloc(size_t n, size_t size) { return size && n > 0x7FFFFFF0u / size ? 0 : malloc(n * size); }   /* ihu_alloc clears */
/* snes9x2010 wants some buffers 16-aligned (the NEON-free path still reads them sixteen at a time). The raw
 * pointer and a magic sit in front, which is what free() learns the block from. */
int posix_memalign(void **p, size_t align, size_t n)
{
  void *raw;
  void **u;
  if (!p || !n) return 22;                                        /* EINVAL */
  if (align < 2 * sizeof(void *)) align = 2 * sizeof(void *);
  raw = malloc(n + align + 2 * sizeof(void *));
  if (!raw) return 12;                                            /* ENOMEM */
  u = (void **)(((size_t)raw + 2 * sizeof(void *) + align - 1) & ~(align - 1));
  u[-2] = (void *)0xA1CEA501u;
  u[-1] = raw;
  *p = u;
  return 0;
}
void *realloc(void *p, size_t n)
{
  void *q = malloc(n);
  if (!q || !p) return q;
  size_t old = ((unsigned *)p)[-2];
  memcpy(q, p, old < n ? old : n);
  free(p);
  return q;
}
char *strdup(const char *s)
{
  size_t n = strlen(s) + 1;
  char *r = malloc(n);
  if (r) memcpy(r, s, n);
  return r;
}

/* ---- numbers ---- */
int abs(int v) { return v < 0 ? -v : v; }
double fabs(double v) { return v < 0 ? -v : v; }
int atoi(const char *s)
{
  unsigned v = 0;
  int neg = 0;
  while (isspace(*s)) s++;
  if (*s == '-' || *s == '+') neg = *s++ == '-';
  while (isdigit(*s)) v = v * 10 + (unsigned)(*s++ - '0');
  return (int)(neg ? 0u - v : v);
}
double atof(const char *s)
{
  double v = 0, part = 1;
  int neg = 0;
  while (isspace(*s)) s++;
  if (*s == '-' || *s == '+') neg = *s++ == '-';
  while (isdigit(*s)) v = v * 10 + (*s++ - '0');
  if (*s == '.') for (s++; isdigit(*s); s++) v += (*s - '0') * (part /= 10);
  return neg ? -v : v;
}

/* 64-bit division, which the compiler calls under this name (divisor first). The quotient only: nothing here
 * takes a 64-bit remainder. The engine divides (a << 16) by 32 bits, which the first branch does in two steps. */
long long __rt_sdiv64(long long by, long long of)
{
  int neg = (by < 0) != (of < 0);
  unsigned long long d = by < 0 ? 0ull - (unsigned long long)by : (unsigned long long)by;
  unsigned long long n = of < 0 ? 0ull - (unsigned long long)of : (unsigned long long)of, q = 0;
  unsigned dl = (unsigned)d, nh = (unsigned)(n >> 32);
  if (!d) return 0;
  if (!(d >> 32) && nh < dl) {                       /* the quotient fits 32 bits: two digits of 16 bits */
    int s = __builtin_clz(dl);
    unsigned v = dl << s, v1 = v >> 16, v0 = v & 0xFFFF;
    unsigned long long u = n << s;
    unsigned uh = (unsigned)(u >> 32), ul = (unsigned)u, u1 = ul >> 16, u0 = ul & 0xFFFF;
    unsigned q1 = uh / v1, r = uh - q1 * v1;
    while (q1 > 0xFFFF || q1 * v0 > ((r << 16) | u1)) { q1--; r += v1; if (r > 0xFFFF) break; }
    unsigned m = (uh << 16) + u1 - q1 * v;
    unsigned q0 = m / v1;
    r = m - q0 * v1;
    while (q0 > 0xFFFF || q0 * v0 > ((r << 16) | u0)) { q0--; r += v1; if (r > 0xFFFF) break; }
    q = ((unsigned long long)q1 << 16) + q0;
  } else {
    unsigned long long r = 0;
    for (int i = 63; i >= 0; i--) {
      r = (r << 1) | ((n >> i) & 1);
      if (r >= d) { r -= d; q |= 1ull << i; }
    }
  }
  return (long long)(neg ? 0ull - q : q);
}

/* ---- numbers from text ---- */
long atol(const char *s) { return strtol(s, 0, 10); }
unsigned long strtoul(const char *s, char **end, int base)
{
  while (isspace(*s)) s++;
  int neg = 0;
  if (*s == '+' || *s == '-') neg = *s++ == '-';
  if ((!base || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
  else if (!base) base = *s == '0' ? 8 : 10;
  unsigned long v = 0;
  for (;; s++) {
    unsigned d = isdigit(*s) ? (unsigned)(*s - '0') : isalpha(*s) ? (unsigned)(tolower(*s) - 'a' + 10) : 99;
    if (d >= (unsigned)base) break;
    v = v * (unsigned long)base + d;
  }
  if (end) *end = (char *)s;
  return neg ? 0UL - v : v;
}
long strtol(const char *s, char **end, int base)
{
  char *e = (char *)s;
  unsigned long v = strtoul(s, &e, base);
  if (end) *end = e;
  return (long)v;
}
double strtod(const char *s, char **end)
{
  while (isspace(*s)) s++;
  int neg = 0;
  if (*s == '+' || *s == '-') neg = *s++ == '-';
  double v = 0;
  while (isdigit(*s)) v = v * 10 + (*s++ - '0');
  if (*s == '.') {
    double p = 1;
    for (s++; isdigit(*s); s++) { p /= 10; v += (*s - '0') * p; }
  }
  if (*s == 'e' || *s == 'E') {
    char *q;
    int e = (int)strtol(s + 1, &q, 10);
    if (q == s + 1) e = 0; else s = q;
    while (e > 0) { v *= 10; e--; }
    while (e < 0) { v /= 10; e++; }
  }
  if (end) *end = (char *)s;
  return neg ? -v : v;
}

static void swap_bytes(char *a, char *b, size_t size)
{
  for (; size; size--, a++, b++) { char t = *a; *a = *b; *b = t; }
}
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *))
{
  char *a = base;
  if (n < 2 || !size) return;
  if (n < 12) {                                          /* insertion in the small pieces */
    for (size_t i = 1; i < n; i++)
      for (size_t j = i; j > 0 && cmp(a + (j - 1) * size, a + j * size) > 0; j--) swap_bytes(a + (j - 1) * size, a + j * size, size);
    return;
  }
  swap_bytes(a + (n / 2) * size, a + (n - 1) * size, size); /* the middle goes last and is the pivot */
  size_t store = 0;
  for (size_t i = 0; i + 1 < n; i++)
    if (cmp(a + i * size, a + (n - 1) * size) < 0) { swap_bytes(a + store * size, a + i * size, size); store++; }
  swap_bytes(a + store * size, a + (n - 1) * size, size);
  qsort(a, store, size, cmp);
  qsort(a + (store + 1) * size, n - store - 1, size, cmp);
}

static unsigned rand_seed = 1;
int rand(void) { rand_seed = rand_seed * 1103515245u + 12345u; return (int)((rand_seed >> 16) & 0x7FFF); }
void srand(unsigned seed) { rand_seed = seed | 1; }

/* ---- printing ---- */
typedef struct { char *at; size_t room; int n; } sink;
static void put(sink *o, char c) { if (o->room > 1) { *o->at++ = c; o->room--; } o->n++; }
static void put_field(sink *o, const char *s, int len, int width, int left, char pad)
{
  if (pad == '0' && len && *s == '-') { put(o, '-'); s++; len--; width--; }
  if (!left) for (int i = len; i < width; i++) put(o, pad);
  for (int i = 0; i < len; i++) put(o, s[i]);
  if (left) for (int i = len; i < width; i++) put(o, ' ');
}
static int digits(char *end, unsigned long long v, unsigned base, int least, char ten)
{
  int n = 0;
  do {                                                       /* the A9 divides in software: use the helpers that exist */
    unsigned long long q = v < 0x100000000ull ? (unsigned)v / base : (unsigned long long)__rt_sdiv64((long long)base, (long long)v);
    unsigned d = (unsigned)(v - q * base);
    *--end = (char)(d < 10 ? '0' + d : ten + d - 10);
    v = q;
    n++;
  } while (v || n < least);
  return n;
}
int vsnprintf(char *out, size_t size, const char *f, va_list ap)
{
  sink o = { out, size, 0 };
  for (; *f; f++) {
    char num[48], pad = ' ';
    int left = 0, width = 0, prec = -1, n = 0;
    if (*f != '%') { put(&o, *f); continue; }
    for (f++; *f == '-' || *f == '0' || *f == '+' || *f == ' ' || *f == '#'; f++) { if (*f == '-') left = 1; if (*f == '0') pad = '0'; }
    if (*f == '*') { width = va_arg(ap, int); f++; if (width < 0) { left = 1; width = -width; } }
    else while (isdigit(*f)) width = width * 10 + *f++ - '0';
    if (*f == '.') {
      prec = 0;
      if (*++f == '*') { prec = va_arg(ap, int); f++; }
      else while (isdigit(*f)) prec = prec * 10 + *f++ - '0';
    }
    int ll = 0;
    while (*f == 'l' || *f == 'h' || *f == 'z') { if (*f == 'l' && f[1] == 'l') { ll = 1; f++; } f++; }   /* int, long and size_t are all 32 bits */
    if (left) pad = ' ';
    switch (*f) {
    case 0: f--; break;
    case 'c': num[0] = (char)va_arg(ap, int); put_field(&o, num, 1, width, left, ' '); break;
    case 's': {
      const char *s = va_arg(ap, const char *);
      if (!s) s = "(null)";
      while ((prec < 0 || n < prec) && s[n]) n++;
      put_field(&o, s, n, width, left, ' ');
      break; }
    case 'd': case 'i': case 'u': case 'x': case 'X': case 'o': case 'p': {
      unsigned long long v = ll ? va_arg(ap, unsigned long long) : va_arg(ap, unsigned);
      int neg = (*f == 'd' || *f == 'i') && (ll ? (long long)v < 0 : (int)(unsigned)v < 0);   /* a 32-bit argument is zero-extended */
      int least = prec < 0 ? 1 : prec > 40 ? 40 : prec;
      n = digits(num + 48, neg ? 0ull - v : v, *f == 'x' || *f == 'X' || *f == 'p' ? 16 : *f == 'o' ? 8 : 10, least, *f == 'X' ? 'A' : 'a');
      if (neg) num[48 - ++n] = '-';
      put_field(&o, num + 48 - n, n, width, left, prec < 0 ? pad : ' ');
      break; }
    case 'f': case 'g': {                              /* six decimals; enough for the settings file */
      double v = va_arg(ap, double);
      int neg = v < 0;
      if (neg) v = -v;
      v += 0.0000005;
      unsigned whole = v < 4294967295.0 ? (unsigned)v : 0xFFFFFFFFu, part = (unsigned)((v - (double)whole) * 1000000.0);
      n = digits(num + 48, part, 10, 6, 'a');
      num[48 - ++n] = '.';
      n += digits(num + 48 - n, whole, 10, 1, 'a');
      if (neg) num[48 - ++n] = '-';
      put_field(&o, num + 48 - n, n, width, left, pad);
      break; }
    default: put(&o, *f);
    }
  }
  if (size) *o.at = 0;
  return o.n;
}
int snprintf(char *out, size_t n, const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  int r = vsnprintf(out, n, fmt, ap);
  va_end(ap);
  return r;
}

/* ---- files ---- */
typedef struct ihu_file {
  HANDLE h;
  int writing, ended, held, at;                        /* the buffer: bytes in it, and how many of them are used */
  int push;                                            /* the one character ungetc put back, or -1 */
  DWORD pos;                                           /* where in the file the buffer ends (reading) or starts (writing) */
  char buf[4096];
} FILE;
static FILE out_file, err_file;                        /* these two are the log, line by line */
FILE *const ihu_stdout = &out_file, *const ihu_stderr = &err_file;

static void wide_path(wchar_t *w, const char *path)
{
  int o = 0;
  while (path[0] == '.' && (path[1] == '/' || path[1] == '\\')) path += 2;
  if (*path != '/' && *path != '\\') {
    for (; g_base[o] && o < 200; o++) w[o] = g_base[o];
    for (const char *d = "data\\"; *d; d++) w[o++] = (wchar_t)*d;
  }
  for (; *path && o < 318; path++) w[o++] = *path == '/' ? L'\\' : (wchar_t)(unsigned char)*path;
  while (o > 1 && w[o - 1] == L'\\') o--;
  w[o] = 0;
}
FILE *fopen(const char *path, const char *mode)
{
  wchar_t w[320];
  int writing = mode[0] == 'w';
  wide_path(w, path);
  HANDLE h = CreateFileW(w, writing ? GENERIC_WRITE : GENERIC_READ, FILE_SHARE_READ, 0, writing ? CREATE_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (h == INVALID_HANDLE_VALUE) { errno = 2; return 0; }
  FILE *f = malloc(sizeof *f);
  if (!f) { CloseHandle(h); return 0; }
  f->h = h;
  f->writing = writing;
  f->push = -1;
  return f;
}
int fflush(FILE *f)
{
  DWORD put = 0;
  if (f == &out_file || f == &err_file || !f->writing || !f->held) return 0;
  BOOL ok = WriteFile(f->h, f->buf, (DWORD)f->held, &put, 0) && put == (DWORD)f->held;
  f->pos += (DWORD)f->held;
  f->held = 0;
  return ok ? 0 : EOF;
}
int fclose(FILE *f)
{
  int r = fflush(f);
  if (f->writing) FlushFileBuffers(f->h);
  CloseHandle(f->h);
  free(f);
  return r;
}
size_t fread(void *to, size_t size, size_t n, FILE *f)
{
  size_t want = size * n, got = 0;
  char *d = to;
  while (got < want) {
    DWORD k = 0;
    if (f->push != -1) { d[got++] = (char)f->push; f->push = -1; continue; }
    size_t have = (size_t)(f->held - f->at);
    if (have) {
      if (have > want - got) have = want - got;
      memcpy(d + got, f->buf + f->at, have);
      f->at += (int)have;
      got += have;
      continue;
    }
    if (want - got >= sizeof f->buf) {                 /* large: straight to where it goes */
      if (!ReadFile(f->h, d + got, want - got, &k, 0) || !k) { f->ended = 1; break; }
      got += k;
      f->pos += k;
      continue;
    }
    if (!ReadFile(f->h, f->buf, sizeof f->buf, &k, 0) || !k) { f->ended = 1; break; }
    f->held = (int)k;
    f->at = 0;
    f->pos += k;
  }
  return size ? got / size : 0;
}
static void log_text(FILE *f, const char *s, size_t n)
{
  for (; n; n--, s++) {
    if (*s != '\n' && f->held < 250) { if (*s != '\r') f->buf[f->held++] = *s; if (*s != '\n') continue; }
    f->buf[f->held] = 0;
    if (f->held) {
      if (f == &err_file) strcpy(plat_last_error, f->buf);
      plat_log(f->buf);
    }
    f->held = 0;
    if (*s != '\n') f->buf[f->held++] = *s;
  }
}
size_t fwrite(const void *p, size_t size, size_t n, FILE *f)
{
  const char *s = p;
  size_t left = size * n;
  if (f == &out_file || f == &err_file) { log_text(f, s, left); return n; }
  while (left) {
    size_t k = sizeof f->buf - (size_t)f->held;
    if (k > left) k = left;
    memcpy(f->buf + f->held, s, k);
    f->held += (int)k;
    s += k;
    left -= k;
    if (f->held == (int)sizeof f->buf && fflush(f)) return 0;
  }
  return n;
}
long ftell(FILE *f) { return f->writing ? (long)f->pos + f->held : (long)f->pos - (f->held - f->at); }
int fseek(FILE *f, long at, int whence)
{
  f->push = -1;
  if (f->writing) fflush(f);
  if (whence == 1) at += ftell(f);
  if (whence == 2) at += (long)GetFileSize(f->h, 0);
  if (at < 0) return -1;
  f->ended = 0;
  if (!f->writing && f->held && at <= (long)f->pos && at >= (long)f->pos - f->held) {
    f->at = f->held - (int)((long)f->pos - at);
    return 0;
  }
  f->held = f->at = 0;
  f->pos = (DWORD)at;
  return SetFilePointer(f->h, at, 0, FILE_BEGIN) == 0xFFFFFFFFu ? -1 : 0;
}
int feof(FILE *f) { return f->ended; }
int ferror(FILE *f) { (void)f; return 0; }
int remove(const char *path) { wchar_t w[320]; wide_path(w, path); return DeleteFileW(w) ? 0 : -1; }
int rename(const char *from, const char *to)
{
  wchar_t a[320], b[320];
  wide_path(a, from);
  wide_path(b, to);
  return MoveFileW(a, b) ? 0 : -1;
}
int mkdir(const char *path, int mode) { wchar_t w[320]; (void)mode; wide_path(w, path); return CreateDirectoryW(w, 0) ? 0 : -1; }

int vfprintf(FILE *f, const char *fmt, va_list ap)
{
  char text[1024];
  int n = vsnprintf(text, sizeof text, fmt, ap);
  fwrite(text, 1, strlen(text), f);
  return n;
}
int fprintf(FILE *f, const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  int r = vfprintf(f, fmt, ap);
  va_end(ap);
  return r;
}
int printf(const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  int r = vfprintf(&out_file, fmt, ap);
  va_end(ap);
  return r;
}
int vsprintf(char *out, const char *fmt, va_list ap) { return vsnprintf(out, 0x7FFFFFFF, fmt, ap); }
int sprintf(char *out, const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  int r = vsnprintf(out, 0x7FFFFFFF, fmt, ap);
  va_end(ap);
  return r;
}
int fputs(const char *s, FILE *f) { size_t n = strlen(s); return fwrite(s, 1, n, f) == n ? 0 : EOF; }
int fputc(int c, FILE *f) { char x = (char)c; return fwrite(&x, 1, 1, f) ? c : EOF; }
int fgetc(FILE *f) { unsigned char c; return fread(&c, 1, 1, f) ? c : EOF; }
int ungetc(int c, FILE *f) { if (c == EOF || f->push != -1) return EOF; f->push = c; f->ended = 0; return c; }
char *fgets(char *out, int n, FILE *f)
{
  int i = 0, c;
  while (i + 1 < n) {
    c = fgetc(f);
    if (c == EOF) break;                                   /* EOF never belongs in the string, line or no line */
    out[i++] = (char)c;
    if (c == '\n') break;
  }
  if (!i) return 0;
  out[i] = 0;
  return out;
}
int setvbuf(FILE *f, char *buf, int mode, size_t size) { (void)f; (void)buf; (void)mode; (void)size; return 0; }
int fseeko(FILE *f, off_t at, int whence) { return fseek(f, (long)at, whence); }
off_t ftello(FILE *f) { return (off_t)ftell(f); }

/* ---- a few small file numbers, for libretro-common's VFS layer: these wrap the FILEs above ---- */
#define IHU_FD_FIRST 3
#define IHU_FD_COUNT 16
static FILE *fds[IHU_FD_COUNT];
int open(const char *path, int flags, ...)
{
  int slot = -1;
  for (int i = 0; i < IHU_FD_COUNT; i++) if (!fds[i]) { slot = i; break; }
  if (slot < 0) { errno = 24; return -1; }
  FILE *f = fopen(path, flags & (1 | 2) ? "wb" : "rb");   /* O_WRONLY and O_RDWR alike write: reading them is not used */
  if (!f) return -1;
  if ((flags & 0x0400) && f) fseek(f, 0, SEEK_END);       /* O_APPEND */
  fds[slot] = f;
  return IHU_FD_FIRST + slot;
}
int close(int fd)
{
  if (fd < IHU_FD_FIRST || fd - IHU_FD_FIRST >= IHU_FD_COUNT || !fds[fd - IHU_FD_FIRST]) return -1;
  int r = fclose(fds[fd - IHU_FD_FIRST]);
  fds[fd - IHU_FD_FIRST] = 0;
  return r;
}
long lseek(int fd, long at, int whence)
{
  if (fd < IHU_FD_FIRST || fd - IHU_FD_FIRST >= IHU_FD_COUNT || !fds[fd - IHU_FD_FIRST]) return -1;
  if (fseek(fds[fd - IHU_FD_FIRST], at, whence)) return -1;
  return ftell(fds[fd - IHU_FD_FIRST]);
}
char *setlocale(int category, const char *locale) { (void)category; (void)locale; return "C"; }
int access(const char *path, int mode)
{
  FILE *f = fopen(path, "rb");
  if (!f) return -1;
  fclose(f);
  (void)mode;
  return 0;
}
char *strpbrk(const char *s, const char *set)
{
  for (; *s; s++) if (strchr(set, *s)) return (char *)s;
  return 0;
}
ssize_t read(int fd, void *buf, size_t n)
{
  if (fd < IHU_FD_FIRST || fd - IHU_FD_FIRST >= IHU_FD_COUNT || !fds[fd - IHU_FD_FIRST]) return -1;
  return (ssize_t)fread(buf, 1, n, fds[fd - IHU_FD_FIRST]);
}
ssize_t write(int fd, const void *buf, size_t n)
{
  if (fd < IHU_FD_FIRST || fd - IHU_FD_FIRST >= IHU_FD_COUNT || !fds[fd - IHU_FD_FIRST]) return -1;
  return (ssize_t)fwrite(buf, 1, n, fds[fd - IHU_FD_FIRST]);
}
int fileno(void *fp)                                       /* borrows a slot for a FILE opened elsewhere: whoever
                                                            * closes that FILE through the fd must not fclose it too,
                                                            * and an fclose without a close leaves the slot dangling */
{
  FILE *f = fp;
  if (!f) return -1;
  for (int i = 0; i < IHU_FD_COUNT; i++) if (fds[i] == f) return IHU_FD_FIRST + i;
  for (int i = 0; i < IHU_FD_COUNT; i++) if (!fds[i]) { fds[i] = f; return IHU_FD_FIRST + i; }
  return -1;
}
int ftruncate(int fd, long at) { (void)fd; (void)at; return 0; }   /* the mapping paths that ask for this are not used here */
char *getcwd(char *buf, size_t n) { if (!n) return 0; buf[0] = '\\'; if (n > 1) buf[1] = 0; return buf; }
char *realpath(const char *path, char *out)
{
  size_t n = strlen(path) + 1;
  char *r = out ? out : malloc(n);
  if (r) strcpy(r, path);
  return r;
}
int stat(const char *path, struct stat *st)
{
  wchar_t w[360];
  WIN32_FIND_DATAW fd;
  HANDLE h;
  wide_path(w, path);
  h = FindFirstFileW(w, &fd);
  if (h == INVALID_HANDLE_VALUE) { errno = 2; return -1; }
  FindClose(h);
  st->st_size = ((long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
  st->st_mode = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 0x4000u : 0x8000u;
  st->st_blksize = 4096;
  st->st_mtime = 0;
  return 0;
}
int fstat(int fd, struct stat *st)
{
  if (fd < IHU_FD_FIRST || fd - IHU_FD_FIRST >= IHU_FD_COUNT || !fds[fd - IHU_FD_FIRST]) return -1;
  st->st_size = GetFileSize(fds[fd - IHU_FD_FIRST]->h, 0);
  st->st_mode = 0x8000u;
  st->st_blksize = 4096;
  st->st_mtime = 0;
  return 0;
}
int chmod(const char *path, int mode) { (void)path; (void)mode; return 0; }
size_t strftime(char *out, size_t n, const char *fmt, const struct tm *tm)
{
  size_t o = 0;
  char num[12];
  for (; *fmt; fmt++) {
    int len = 0;
    if (*fmt == '%') {
      fmt++;
      switch (*fmt) {
      case 0: fmt--; continue;
      case '%': if (o + 1 < n) out[o++] = '%'; continue;
      case 'Y': len = snprintf(num, sizeof num, "%04d", tm->tm_year + 1900); break;
      case 'm': len = snprintf(num, sizeof num, "%02d", tm->tm_mon + 1); break;
      case 'd': len = snprintf(num, sizeof num, "%02d", tm->tm_mday); break;
      case 'H': len = snprintf(num, sizeof num, "%02d", tm->tm_hour); break;
      case 'M': len = snprintf(num, sizeof num, "%02d", tm->tm_min); break;
      case 'S': len = snprintf(num, sizeof num, "%02d", tm->tm_sec); break;
      case 'j': len = snprintf(num, sizeof num, "%03d", tm->tm_yday + 1); break;
      default: num[0] = '%'; num[1] = *fmt; len = 2; break;
      }
      for (int i = 0; i < len && o + 1 < n; i++) out[o++] = num[i];
    } else if (o + 1 < n) out[o++] = *fmt;
  }
  out[o] = 0;
  return o;
}
int putchar(int c) { char x = (char)c; fwrite(&x, 1, 1, &out_file); return c; }
int puts(const char *s) { return printf("%s\n", s); }

/* ---- scanning: %d %i %x %o %s %[...] with a width, which is all the settings file needs ---- */
typedef struct { const char *s; FILE *f; int back; } source;
static int get(source *in)
{
  int c = in->back;
  if (c != -2) { in->back = -2; return c; }
  if (in->s) return *in->s ? (unsigned char)*in->s++ : EOF;
  char x;
  return fread(&x, 1, 1, in->f) ? (unsigned char)x : EOF;
}
static int scan(source *in, const char *f, va_list ap)
{
  int done = 0, c;
  for (; *f; f++) {
    if (isspace(*f)) { while (isspace(c = get(in))) {} in->back = c; continue; }
    if (*f != '%') { if ((c = get(in)) != (unsigned char)*f) { in->back = c; return done ? done : c == EOF ? EOF : 0; } continue; }
    int width = 0, n = 0;
    for (f++; isdigit(*f); f++) width = width * 10 + *f - '0';
    if (!width) width = 0x7FFFFFFF;
    if (*f != '[') { while (isspace(c = get(in))) {} in->back = c; if (c == EOF) return done ? done : EOF; }
    if (*f == 's' || *f == '[') {
      const char *set = 0, *end = 0;
      int inverse = 0;
      if (*f == '[') {
        set = f + 1;
        if (*set == '^') { inverse = 1; set++; }
        end = strchr(set + 1, ']');
        if (!end) return done;
        f = end;
      }
      char *to = va_arg(ap, char *);
      for (; n < width; n++) {
        c = get(in);
        int ok = c != EOF;
        if (ok && set) { int in_set = 0; for (const char *p = set; p < end; p++) in_set |= (unsigned char)*p == c; ok = in_set != inverse; }
        else if (ok) ok = !isspace(c);
        if (!ok) { in->back = c; break; }
        to[n] = (char)c;
      }
      if (!n) return done;
      to[n] = 0;
      done++;
    } else {
      int ll = 0;
      while (*f == 'l' || *f == 'h' || *f == 'z') { if (*f == 'l' && f[1] == 'l') { ll = 1; f++; } f++; }
      unsigned long long v = 0;
      unsigned base = *f == 'x' || *f == 'X' ? 16 : *f == 'o' ? 8 : 10;
      int neg = 0;
      c = get(in);
      if (c == '-' || c == '+') { neg = c == '-'; c = get(in); }
      if (*f == 'i' && c == '0') { n = 1; base = 8; c = get(in); if (c == 'x' || c == 'X') { base = 16; c = get(in); } }
      for (; n < width; c = get(in), n++) {
        unsigned d = isdigit(c) ? (unsigned)(c - '0') : isalpha(c) ? (unsigned)(tolower(c) - 'a' + 10) : 99;
        if (d >= base) break;
        v = v * base + d;
      }
      in->back = c;
      if (!n) return done;
      if (ll) *va_arg(ap, unsigned long long *) = neg ? 0ull - v : v;
      else *va_arg(ap, unsigned *) = neg ? 0u - (unsigned)v : (unsigned)v;
      done++;
    }
  }
  return done;
}
int sscanf(const char *s, const char *fmt, ...)
{
  source in = { s, 0, -2 };
  va_list ap;
  va_start(ap, fmt);
  int r = scan(&in, fmt, ap);
  va_end(ap);
  return r;
}
int fscanf(FILE *f, const char *fmt, ...)
{
  source in = { 0, f, -2 };
  va_list ap;
  va_start(ap, fmt);
  int r = scan(&in, fmt, ap);
  va_end(ap);
  if (in.back >= 0 && f->at) f->at--;                  /* the one character read too many is still in the buffer */
  return r;
}

/* ---- the rest ---- */
char *getenv(const char *name) { (void)name; return 0; }
int system(const char *cmd) { (void)cmd; return -1; }
int isatty(int fd) { (void)fd; return 0; }
void exit(int code) { plat_log("the engine called exit"); (void)code; plat_failed(); }
void abort(void) { exit(3); }

/* ---- time: the unit's clock, broken down by hand; there are no zones here, UTC is local ---- */
typedef struct { unsigned short wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } ihu_systemtime;

static long days_from_civil(long y, unsigned m, unsigned d)
{
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + (long)(yoe * 365 + yoe / 4 - yoe / 100) + (long)doy - 719468;
}
time_t time(time_t *t)
{
  ihu_systemtime st;
  GetSystemTime(&st);
  time_t s = days_from_civil(st.wYear, st.wMonth, st.wDay) * 86400L
           + st.wHour * 3600L + st.wMinute * 60L + st.wSecond;
  if (t) *t = s;
  return s;
}
clock_t clock(void) { return (clock_t)GetTickCount(); }
int clock_gettime(int clock_id, struct timespec *tv)
{
  DWORD ms = GetTickCount();
  (void)clock_id;
  tv->tv_sec = (time_t)ms / 1000;
  tv->tv_nsec = (long)(ms % 1000) * 1000000L;
  return 0;
}
int nanosleep(const struct timespec *req, struct timespec *rem)
{
  (void)rem;
  Sleep(req->tv_sec * 1000u + (unsigned)((req->tv_nsec + 999999L) / 1000000L));
  return 0;
}
unsigned sleep(unsigned seconds) { Sleep(seconds * 1000u); return 0; }
double difftime(time_t a, time_t b) { return (double)a - (double)b; }

static struct tm *break_down(time_t t, struct tm *tm)
{
  long days = (long)(t / 86400), rem = t - days * 86400;
  if (rem < 0) { rem += 86400; days--; }
  days += 719468;
  long era = (days >= 0 ? days : days - 146096) / 146097;
  unsigned doe = (unsigned)(days - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long y = (long)yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  unsigned d = doy - (153 * mp + 2) / 5 + 1;
  unsigned m = mp + (mp < 10 ? 3 : -9);
  y += (long)(m <= 2);
  tm->tm_sec = (int)(rem % 60);
  tm->tm_min = (int)(rem / 60 % 60);
  tm->tm_hour = (int)(rem / 3600);
  tm->tm_mday = (int)d;
  tm->tm_mon = (int)m - 1;
  tm->tm_year = (int)y - 1900;
  tm->tm_wday = (int)(((days - 719468 + 4) % 7 + 7) % 7);
  tm->tm_yday = (int)doy;
  tm->tm_isdst = 0;
  return tm;
}
static struct tm broken;
struct tm *gmtime(const time_t *t) { return break_down(*t, &broken); }
struct tm *localtime(const time_t *t) { return break_down(*t, &broken); }
int localtime_r(const time_t *t, struct tm *out) { break_down(*t, out); return 0; }

/* ---- directories: the engine walks folders through this, never through Win32 ---- */
struct ihu_dir
{
  HANDLE find;
  WIN32_FIND_DATAW fd;
  struct dirent ent;
  int first;
};
DIR *opendir(const char *path)
{
  wchar_t w[360];
  wide_path(w, path);
  int n = 0;
  while (w[n]) n++;
  if (n && w[n - 1] == L'\\') n--;
  for (const wchar_t *s = L"\\*"; *s && n < 350; s++) w[n++] = *s;
  w[n] = 0;
  DIR *d = calloc(1, sizeof *d);
  if (!d) return 0;
  d->find = FindFirstFileW(w, &d->fd);
  if (d->find == INVALID_HANDLE_VALUE) { free(d); return 0; }
  d->first = 1;
  return d;
}
struct dirent *readdir(DIR *d)
{
  if (!d->first && !FindNextFileW(d->find, &d->fd)) return 0;
  d->first = 0;
  int i = 0;
  for (; i < 259 && d->fd.cFileName[i]; i++) d->ent.d_name[i] = (char)d->fd.cFileName[i];
  d->ent.d_name[i] = 0;
  return &d->ent;
}
int closedir(DIR *d)
{
  if (!d) return -1;
  FindClose(d->find);
  free(d);
  return 0;
}

/* ---- the compiler's helpers for 64-bit and double work, which no CRT is here to give.
   The Windows ARM calling convention gives a helper its divisor first (as __rt_sdiv64 above already has it). ---- */
unsigned long long __rt_udiv64(unsigned long long by, unsigned long long of)
{
  unsigned long long r = 0, q = 0;
  if (!by) return 0;
  for (int i = 63; i >= 0; i--) {
    r = (r << 1) | ((of >> i) & 1);
    if (r >= by) { r -= by; q |= 1ull << i; }
  }
  return q;
}

double __i64tod(long long i)
{
  union { double d; unsigned long long u; } v;
  unsigned long long m = i < 0 ? 0ull - (unsigned long long)i : (unsigned long long)i;
  int n = 0;
  unsigned long long man;
  while (m >> n) n++;
  if (!m) { v.u = 0; return v.d; }
  if (n > 53) {
    int s = n - 53;
    man = (m >> s) + ((m >> (s - 1)) & 1);                 /* round the bits that fall off */
    if (man >> 53) { man >>= 1; n++; }
  } else man = m << (53 - n);
  v.u = (i < 0 ? 1ull << 63 : 0) | ((unsigned long long)(n + 1022) << 52) | (man & ((1ull << 52) - 1));
  return v.d;
}
double __u64tod(unsigned long long m)
{
  union { double d; unsigned long long u; } v;
  int n = 0;
  unsigned long long man;
  while (m >> n) n++;
  if (!m) { v.u = 0; return v.d; }
  if (n > 53) {
    int s = n - 53;
    man = (m >> s) + ((m >> (s - 1)) & 1);
    if (man >> 53) { man >>= 1; n++; }
  } else man = m << (53 - n);
  v.u = ((unsigned long long)(n + 1022) << 52) | (man & ((1ull << 52) - 1));
  return v.d;
}
long long __dtoi64(double d)
{
  union { double d; unsigned long long u; } v;
  int e, sh;
  unsigned long long m;
  long long r;
  v.d = d;
  e = (int)((v.u >> 52) & 0x7FF);
  if (e < 1023) return 0;                                  /* |d| < 1: cut to nothing, as C wants */
  m = (v.u & ((1ull << 52) - 1)) | (1ull << 52);
  sh = 1075 - e;
  r = sh >= 64 ? 0 : (long long)(m >> (unsigned long long)sh);
  if (sh < 0 && e < 1186) r = (long long)(m << (unsigned long long)-sh);   /* past 2^63 nothing sensible remains */
  return (v.u >> 63) ? 0ll - r : r;
}
float __u64tos(unsigned long long u) { return (float)__u64tod(u); }

/* ---- math: modest precision, which is all the FM tables and the NSF want; sqrt is hardware ---- */
double sqrt(double v) { return __builtin_sqrt(v); }
float sqrtf(float v) { return __builtin_sqrtf(v); }
float fabsf(float v) { return v < 0 ? -v : v; }
double floor(double v) { long long t = (long long)v; double d = (double)t; return d > v ? d - 1.0 : d; }
double ceil(double v) { long long t = (long long)v; double d = (double)t; return d < v ? d + 1.0 : d; }

static double sin_core(double x)
{
  long long q = (long long)(x * 0.6366197723675814 + (x >= 0 ? 0.5 : -0.5));    /* the quarter turn it lies in */
  double y = x - (double)q * 1.5707963267948966, z = y * y;
  double sy = y * (1.0 + z * (-1.6666654611e-1 + z * (8.3321608736e-3 + z * -1.9515295891e-4)));
  double cy = 1.0 + z * (-4.166623799e-2 + z * (1.388463593e-3 + z * -2.443370005e-5));
  q = (q % 4 + 4) % 4;
  return q == 0 ? sy : q == 1 ? cy : q == 2 ? -sy : -cy;
}
double sin(double x) { return sin_core(x); }
double cos(double x) { return sin_core(x + 1.5707963267948966); }
float sinf(float v) { return (float)sin(v); }
float cosf(float v) { return (float)cos(v); }

double atan(double x)
{
  int neg = 0, flip = 0;
  if (x < 0) { neg = 1; x = -x; }
  if (x > 1.0) { flip = 1; x = 1.0 / x; }
  double z = x * x;
  double r = -1.3485655e-2;
  r = r * z + 5.7477314e-2; r = r * z - 1.2123917e-1; r = r * z + 1.9565563e-1;
  r = r * z - 3.3299458e-1; r = r * z + 9.9999109e-1;
  r = x - x * z * r;
  if (flip) r = 1.5707963267948966 - r;
  return neg ? -r : r;
}

double exp(double x)
{
  if (x > 709.78) return HUGE_VAL;
  if (x < -745.2) return 0.0;
  long long n = (long long)(x * 1.4426950408889634 + (x >= 0 ? 0.5 : -0.5));
  double f = x - (double)n * 0.6931471805599453;
  double r = 2.03691e-4;
  r = r * f + 1.3887611e-3; r = r * f + 8.33323347e-3; r = r * f + 4.16676503e-2;
  r = r * f + 1.66665759e-1; r = r * f + 4.99999999e-1; r = r * f + 1.0; r = r * f + 1.0;
  union { double d; unsigned long long u; } v;
  v.d = r;
  v.u += (unsigned long long)(n + 1023) << 52;            /* times 2 to the n, in the exponent bits */
  return v.d;
}

double log(double x)
{
  if (x <= 0) return x < 0 ? NAN : -HUGE_VAL;
  union { double d; unsigned long long u; } v;
  v.d = x;
  int e = (int)((v.u >> 52) & 0x7FF) - 1023;
  if (e == -1023) { v.d = x * 4503599627370496.0; e = -1023 - 52; }   /* denormals, which nothing here makes */
  v.u = (v.u & 0xFFFFFFFFFFFFFull) | 0x3FF0000000000000ull;           /* the mantissa, between 1 and 2 */
  double m = v.d, s = (m - 1.0) / (m + 1.0), s2 = s * s;              /* 2 atanh, which converges quickly here */
  double r = 1.11107e-1;
  r = r * s2 + 1.42754e-1; r = r * s2 + 2.00001e-1; r = r * s2 + 3.3333318e-1; r = r * s2 + 1.0;
  return 2.0 * s * r + (double)e * 0.6931471805599453;
}

double pow(double base, double e)
{
  if (base == 1.0) return 1.0;
  if (e == 0.0) return 1.0;
  if (base <= 0) return 0.0;
  return exp(e * log(base));
}
