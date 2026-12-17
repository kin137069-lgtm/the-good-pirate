#ifndef _STDLIB_H
#define _STDLIB_H
#include <stddef.h>
void abort(void); void exit(int);
void*malloc(size_t); void*calloc(size_t,size_t); void*realloc(void*,size_t); void free(void*);
char*getenv(const char*); int atoi(const char*); long atol(const char*); long strtol(const char*,char**,int);
unsigned long strtoul(const char*,char**,int);
#endif
