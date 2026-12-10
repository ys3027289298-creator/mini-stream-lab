#include <stdio.h>
#include <string.h>
#include "crossblock.h"
int main(void) {
    cb_t s;
    memset(&s, 0, sizeof s);
    memcpy(s.a, "hello ", 6); s.alen = 6;
    memcpy(s.b, "world", 5); s.blen = 5;
    char out[64];
    size_t n = cb_join(&s, out, sizeof out);
    out[n] = 0;
    printf("crossblock: [%s] len=%zu (expect 11)\n", out, n);
    if (n != 11) { printf("crossblock: FAIL 第二块丢了\n"); return 1; }
    return 0;
}
