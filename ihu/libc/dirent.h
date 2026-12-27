#pragma once
#include <stddef.h>
struct dirent
{
  char d_name[260];
};
typedef struct ihu_dir DIR;
DIR *opendir(const char *path);
struct dirent *readdir(DIR *d);
int closedir(DIR *d);
