/* Host test: cc -O2 -Wall -Wextra -o /tmp/ac4_log_trim_test \
 *   src/ios/ac4_log_trim_test.c && /tmp/ac4_log_trim_test */
#include "ac4_log_trim.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    int n = 0;
    /* partial first line dropped, whole lines kept */
    const char *a = "DICT fps=3\nAC4VERDICT fps=4\n";
    assert(ac4_log_tail_start(a, strlen(a)) == 11); n++;
    /* already line-aligned: first byte newline drops only it */
    const char *b = "\nline2\n";
    assert(ac4_log_tail_start(b, strlen(b)) == 1); n++;
    /* no newline: single partial line kept whole */
    const char *c = "partial-no-newline";
    assert(ac4_log_tail_start(c, strlen(c)) == 0); n++;
    /* newline only at end: one line, kept whole */
    const char *d = "only-line\n";
    assert(ac4_log_tail_start(d, strlen(d)) == 0); n++;
    /* cut inside a UTF-8 sequence before the newline: the
     * fragment (incl. orphan continuation bytes) is dropped */
    const char e[] = "\x82\xac tail\nnext\n";
    assert(ac4_log_tail_start(e, sizeof e - 1) == 8); n++;
    /* empty / NULL */
    assert(ac4_log_tail_start("", 0) == 0); n++;
    assert(ac4_log_tail_start(NULL, 5) == 0); n++;
    /* CRLF: cut after \n leaves no stray \r line */
    const char *f = "frag\r\nline\r\n";
    assert(ac4_log_tail_start(f, strlen(f)) == 6); n++;
    printf("ac4_log_trim_test PASS %d checks\n", n);
    return 0;
}
