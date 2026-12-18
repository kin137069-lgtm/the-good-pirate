#ifndef _ERRNO_H
#define _ERRNO_H
#ifdef __cplusplus
extern "C" {
#endif
int *__error(void);
#ifdef __cplusplus
}
#endif
#define errno (*__error())
#endif
