/* romdb.c - the games on the USB sticks. The unit shows every inserted stick as the folder \UH<number>; the list is
 * what one finds there, at the top and one folder deep. shell.cpp asks for it again on every open of the picker. */
#include <ihu/ihu.h>
#include "plat.h"

static wchar_t paths[ROM_LIMIT][600];                      /* deep sticks can stack \UHn + a long folder + a long name; wsprintfW does not bound */
static char titles[ROM_LIMIT][96];
static int count;

static void wcopy(wchar_t *d, const wchar_t *s) { while ((*d++ = *s++)) {} }
static void scopy(char *d, const char *s) { while ((*d++ = *s++)) {} }
static int icmp(const char *a, const char *b)
{
  for (;; a++, b++) {
    int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
    if (x != y) return x - y;
    if (!x) return 0;
  }
}

static int has_snes_extension(const wchar_t *name)         /* .sfc and .smc, upper or lower */
{
  const wchar_t *dot = 0, *s;
  wchar_t a, b, c;
  for (s = name; *s; s++) if (*s == L'.') dot = s;
  if (!dot || !dot[1] || !dot[2] || !dot[3] || dot[4]) return 0;
  a = dot[1] >= L'A' && dot[1] <= L'Z' ? dot[1] + 32 : dot[1];
  b = dot[2] >= L'A' && dot[2] <= L'Z' ? dot[2] + 32 : dot[2];
  c = dot[3] >= L'A' && dot[3] <= L'Z' ? dot[3] + 32 : dot[3];
  return a == L's' && ((b == L'f' && c == L'c') || (b == L'm' && c == L'c'));
}

static int add(const wchar_t *path)
{
  const wchar_t *base = path, *s;
  size_t n;
  if (count >= ROM_LIMIT) return 0;
  for (s = path; *s; s++) if (*s == L'\\') base = s + 1;
  wcopy(paths[count], path);
  for (n = 0; base[n] && n < sizeof titles[0] - 5; n++) titles[count][n] = (char)base[n];
  titles[count][n] = 0;
  if (n >= 4 && has_snes_extension(base)) titles[count][n - 4] = 0;
  count++;
  return 1;
}

static void scan_folder(const wchar_t *folder, int depth)
{
  wchar_t pattern[604];
  WIN32_FIND_DATAW fd;
  HANDLE h;
  wsprintfW(pattern, L"%s\\*", folder);
  h = FindFirstFileW(pattern, &fd);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
      if (has_snes_extension(fd.cFileName)) {
        wchar_t full[600];
        wsprintfW(full, L"%s\\%s", folder, fd.cFileName);
        add(full);
      }
    } else if (depth < 1 && fd.cFileName[0] != L'.') {
      wchar_t sub[600];
      wsprintfW(sub, L"%s\\%s", folder, fd.cFileName);
      scan_folder(sub, depth + 1);
    }
  } while (count < ROM_LIMIT && FindNextFileW(h, &fd));
  FindClose(h);
}

int romdb_scan(void)
{
  WIN32_FIND_DATAW fd;
  HANDLE h;
  count = 0;
  h = FindFirstFileW(L"\\UH*", &fd);
  if (h == INVALID_HANDLE_VALUE) return 0;
  do
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      wchar_t root[600];
      wsprintfW(root, L"\\%s", fd.cFileName);
      scan_folder(root, 0);
    }
  while (count < ROM_LIMIT && FindNextFileW(h, &fd));
  FindClose(h);
  {                                                        /* a short list, by title, so it reads like one */
    int i, j;
    for (i = 1; i < count; i++) {
      wchar_t p[600];
      char t[96];
      wcopy(p, paths[i]);
      scopy(t, titles[i]);
      for (j = i; j > 0 && icmp(titles[j - 1], t) > 0; j--) {
        wcopy(paths[j], paths[j - 1]);
        scopy(titles[j], titles[j - 1]);
      }
      wcopy(paths[j], p);
      scopy(titles[j], t);
    }
  }
  return count;
}

const wchar_t *romdb_path(int i) { return i >= 0 && i < count ? paths[i] : 0; }
const char *romdb_title(int i) { return i >= 0 && i < count ? titles[i] : 0; }
