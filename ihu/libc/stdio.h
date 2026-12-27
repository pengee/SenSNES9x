#pragma once
#include <stddef.h>
#include <stdarg.h>
typedef struct ihu_file FILE;
extern FILE *const ihu_stdout, *const ihu_stderr;
#define stdout ihu_stdout
#define stderr ihu_stderr
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
FILE *fopen(const char *path, const char *mode);
int fclose(FILE *f);
size_t fread(void *p, size_t size, size_t n, FILE *f);
size_t fwrite(const void *p, size_t size, size_t n, FILE *f);
int fseek(FILE *f, long at, int whence);
long ftell(FILE *f);
int feof(FILE *f);
int ferror(FILE *f);
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
int fflush(FILE *f);
int remove(const char *path);
int rename(const char *from, const char *to);
int printf(const char *fmt, ...);
int fprintf(FILE *f, const char *fmt, ...);
int vfprintf(FILE *f, const char *fmt, va_list ap);
int snprintf(char *out, size_t n, const char *fmt, ...);
int vsnprintf(char *out, size_t n, const char *fmt, va_list ap);
int sscanf(const char *s, const char *fmt, ...);
int fscanf(FILE *f, const char *fmt, ...);
int puts(const char *s);
int putchar(int c);
typedef long off_t;
int sprintf(char *out, const char *fmt, ...);
int vsprintf(char *out, const char *fmt, va_list ap);
int fputs(const char *s, FILE *f);
int fputc(int c, FILE *f);
#define putc fputc
#define getc fgetc
int fgetc(FILE *f);
int ungetc(int c, FILE *f);
char *fgets(char *out, int n, FILE *f);
int setvbuf(FILE *f, char *buf, int mode, size_t size);
int fseeko(FILE *f, off_t at, int whence);
off_t ftello(FILE *f);
