#pragma once
#include <time.h>
#include <sys/types.h>
#define STDOUT_FILENO 1
#define F_OK 0
#define R_OK 4
#define W_OK 2
int isatty(int fd);
int nanosleep(const struct timespec *req, struct timespec *rem);
int access(const char *path, int mode);
unsigned sleep(unsigned seconds);
ssize_t read(int fd, void *buf, size_t n);
ssize_t write(int fd, const void *buf, size_t n);
int fileno(void *f);
int ftruncate(int fd, long at);
char *getcwd(char *buf, size_t n);
