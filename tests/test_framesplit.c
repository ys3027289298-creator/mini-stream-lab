#include <stdio.h>
#include <string.h>
#include "framesplit.h"
int main(void) {
    unsigned char buf[64];
    size_t k = 0;
    unsigned char p1[4] = {'a','b','c','d'};
    buf[k++] = 4; buf[k++] = 0; buf[k++] = 0; buf[k++] = 0;
    memcpy(buf + k, p1, 4); k += 4;
    buf[k++] = 200; buf[k++] = 0; buf[k++] = 0; buf[k++] = 0;
    buf[k++] = 'x';
    fs_t s;
    fs_init(&s, buf, k);
    const unsigned char *p; size_t n;
    printf("frame1: %ld len=%zu\n", fs_next(&s, &p, &n), n);
    long o2 = fs_next(&s, &p, &n);
    printf("frame2: %ld len=%zu (only 1 byte left)\n", o2, n);
    if (o2 >= 0 && n > 1) { printf("framesplit: FAIL 长度头超了剩余字节还返回成功\n"); return 1; }
    return 0;
}
