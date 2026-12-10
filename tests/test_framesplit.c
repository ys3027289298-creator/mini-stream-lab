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
    const unsigned char *p;
    size_t n1 = 0, n2 = 0;
    long o1 = fs_next(&s, &p, &n1);
    printf("frame1: off=%ld len=%zu (expect off=0 len=4)\n", o1, n1);
    long o2 = fs_next(&s, &p, &n2);
    printf("frame2: off=%ld len=%zu (only 1 byte left, expect off=-1)\n", o2, n2);
    if (o1 != 0 || n1 != 4) { printf("framesplit: FAIL 第一帧解析错\n"); return 1; }
    if (o2 >= 0) { printf("framesplit: FAIL 长度头超了剩余字节还返回成功\n"); return 1; }
    return 0;
}
