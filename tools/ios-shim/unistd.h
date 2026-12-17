#ifndef _UNISTD_H
#define _UNISTD_H
#include <stddef.h>
int getpid(void); int access(const char*,int); int rmdir(const char*); int unlink(const char*);
int usleep(unsigned int); unsigned int sleep(unsigned int);
#define F_OK 0
#define R_OK 4
#define W_OK 2
#endif
