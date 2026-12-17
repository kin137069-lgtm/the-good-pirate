#ifndef _STDIO_H
#define _STDIO_H
#include <stddef.h>
typedef struct FILE FILE;
extern FILE* stderr; extern FILE* stdout; extern FILE* stdin;
int fprintf(FILE*,const char*,...);
int printf(const char*,...);
int snprintf(char*,size_t,const char*,...);
int sscanf(const char*,const char*,...);
int fputc(int,FILE*); int fputs(const char*,FILE*);
FILE*fopen(const char*,const char*); int fclose(FILE*);
size_t fread(void*,size_t,size_t,FILE*); size_t fwrite(const void*,size_t,size_t,FILE*);
int fseek(FILE*,long,int); long ftell(FILE*); int fflush(FILE*);
int remove(const char*); void perror(const char*);
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define EOF (-1)
#endif
