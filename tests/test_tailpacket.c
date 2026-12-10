#include <stdio.h>
#include "tailpacket.h"
int main(void) {
    unsigned char b[16];
    b[0] = 10; b[1] = 0;
    b[2] = 'a'; b[3] = 'b';
    tp_t s;
    tp_init(&s, b, 4);
    const unsigned char *p; size_t n; int part = 0;
    int got = tp_next(&s, &p, &n, &part);
    printf("tailpacket: got=%d len=%zu partial=%d (expect partial=1)\n", got, n, part);
    if (part != 1) { printf("tailpacket: FAIL 尾包没标成不完整\n"); return 1; }
    return 0;
}
