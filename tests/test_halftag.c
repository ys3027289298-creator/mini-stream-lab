#include <stdio.h>
#include <string.h>
#include "halftag.h"
int main(void) {
    ht_t s;
    memset(&s, 0, sizeof s);
    char out[64];
    size_t n = ht_feed(&s, "a<b>c", 5, out, sizeof out);
    out[n] = 0;
    printf("halftag: [%s] len=%zu (expect [ac] 2)\n", out, n);
    if (n != 2) { printf("halftag: FAIL 标签内容被当正文\n"); return 1; }
    return 0;
}
