#pragma once
#include <stddef.h>
#define RAND_MAX 32767                                          /* the rand() below yields this range, as POSIX says */
void *malloc(size_t n);
void *calloc(size_t n, size_t size);
void *realloc(void *p, size_t n);
void free(void *p);
int posix_memalign(void **p, size_t align, size_t n);            /* free() knows these blocks too */
int abs(int v);
int atoi(const char *s);
double atof(const char *s);
void exit(int code) __attribute__((noreturn));
void abort(void) __attribute__((noreturn));
char *getenv(const char *name);
int system(const char *cmd);
long strtol(const char *s, char **end, int base);
unsigned long strtoul(const char *s, char **end, int base);
double strtod(const char *s, char **end);
long atol(const char *s);
void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));
int rand(void);
void srand(unsigned seed);
char *realpath(const char *path, char *out);
