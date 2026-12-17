#ifndef _TIME_H
#define _TIME_H
typedef long time_t;
struct timespec { time_t tv_sec; long tv_nsec; };
struct tm { int tm_sec,tm_min,tm_hour,tm_mday,tm_mon,tm_year,tm_wday,tm_yday,tm_isdst; long tm_gmtoff; const char*tm_zone; };
#define CLOCK_MONOTONIC 6
#define CLOCK_REALTIME 0
int clock_gettime(int, struct timespec*);
int nanosleep(const struct timespec*,struct timespec*);
struct tm*localtime_r(const time_t*,struct tm*);
struct tm*gmtime_r(const time_t*,struct tm*);
time_t timegm(struct tm*); time_t time(time_t*);
#endif
