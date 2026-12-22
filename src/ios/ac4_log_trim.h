/* Round26 log-retention helper (pure C, host-testable).
 * A tail-keep trim cuts at an arbitrary byte offset, so the kept
 * tail normally starts mid-line (possibly mid-UTF-8-sequence):
 * the first retained "line" is an unparsable fragment of e.g. an
 * AC4VERDICT line and can be mistaken for a real record. Align
 * the cut to just after the first newline in the tail.
 * Returns the offset to start keeping from. If there is no
 * newline, or nothing after the first newline, the whole tail is
 * one (partial) line and is kept as-is: dropping it would lose
 * the only retained evidence. */
#ifndef AC4_LOG_TRIM_H
#define AC4_LOG_TRIM_H
#include <stddef.h>
#include <string.h>
static inline size_t ac4_log_tail_start(const char *buf, size_t len) {
    if (!buf || len == 0) return 0;
    const char *nl = (const char *)memchr(buf, '\n', len);
    if (!nl) return 0;
    size_t start = (size_t)(nl - buf) + 1;
    return start < len ? start : 0;
}
#endif
