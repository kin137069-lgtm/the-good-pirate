#ifndef _SIGNAL_H
#define _SIGNAL_H
typedef void (*sighandler_t)(int);
sighandler_t signal(int,sighandler_t);
#define SIGALRM 14
#endif
