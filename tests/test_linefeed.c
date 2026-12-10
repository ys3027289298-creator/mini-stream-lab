#include <stdio.h>
#include <string.h>
#include "linefeed.h"
int main(void) {
    const char *buf = "aa\nbb\ncc";
    lf_t s;
    lf_init(&s, buf, strlen(buf));
    const char *ln; size_t n;
    for (int i = 0; i < 3; i++) {
        long off = lf_next(&s, &ln, &n);
        printf("linefeed: %d off=%ld len=%zu\n", i, off, n);
    }
    return 0;
}
