#pragma once
#include <stddef.h>
#define S_IFREG 0x8000
#define S_IFDIR 0x4000
#define S_ISDIR(m) (((m) & 0xF000) == S_IFDIR)
#define S_ISREG(m) (((m) & 0xF000) == S_IFREG)
#define S_ISCHR(m) (((m) & 0xF000) == 0x2000)
#define S_ISBLK(m) (((m) & 0xF000) == 0x6000)
#define S_ISFIFO(m) ((m) == 0x1000)
#define S_ISLNK(m) (((m) & 0xF000) == 0xA000)
struct stat
{
  unsigned st_mode;
  long long st_size;
  long st_blksize;
  long st_mtime;
};
int mkdir(const char *path, int mode);
int stat(const char *path, struct stat *st);
int fstat(int fd, struct stat *st);
int chmod(const char *path, int mode);
