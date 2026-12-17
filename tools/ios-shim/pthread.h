#ifndef AC4_IOS_SHIM_PTHREAD_H
#define AC4_IOS_SHIM_PTHREAD_H
typedef struct { long _opaque[8]; } pthread_mutex_t;
typedef struct { long _opaque[8]; } pthread_mutexattr_t;
typedef unsigned long pthread_t;
#define PTHREAD_MUTEX_INITIALIZER {{0}}
int pthread_mutex_init(pthread_mutex_t*,const pthread_mutexattr_t*);
int pthread_mutex_destroy(pthread_mutex_t*);
int pthread_mutex_lock(pthread_mutex_t*);
int pthread_mutex_unlock(pthread_mutex_t*);
int pthread_mutex_trylock(pthread_mutex_t*);
pthread_t pthread_self(void);
int pthread_equal(pthread_t,pthread_t);
#endif
