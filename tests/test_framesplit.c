#include <stdio.h>
#include <string.h>
#include "framesplit.h"

/* 帧切分：四字节长度头加负载。 */
int main(void) {
    unsigned char buf[64];
    size_t k = 0;
    unsigned char p1[4] = {'a','b','c','d'};
    buf[k++] = 4; buf[k++] = 0; buf[k++] = 0; buf[k++] = 0;
    memcpy(buf + k, p1, 4); k += 4;
    buf[k++] = 200; buf[k++] = 0; buf[k++] = 0; buf[k++] = 0;
    buf[k++] = 'x';  /* 长度头声称 200，其后只剩 1 字节 */

    fs_t s;
    fs_init(&s, buf, k);
    const unsigned char *p; size_t n;

    long o1 = fs_next(&s, &p, &n);
    printf("frame1: off=%ld len=%zu (expect off=0 len=4 payload abcd)\n", o1, n);
    if (o1 < 0 || n != 4 || memcmp(p, "abcd", 4) != 0) {
        printf("framesplit: FAIL 第一个完整帧切错\n");
        return 1;
    }

    long o2 = fs_next(&s, &p, &n);
    printf("frame2: off=%ld len=%zu (header=200, only 1 byte left; expect -1)\n", o2, n);
    if (o2 >= 0 && n > 1) {
        printf("framesplit: FAIL 长度头超了剩余字节还返回成功\n");
        return 1;
    }
    if (o2 != -1) {
        printf("framesplit: FAIL 截断帧未被拒绝 (got off=%ld)\n", o2);
        return 1;
    }
    printf("framesplit: OK 截断帧被拒绝，未交出越界负载\n");
    return 0;
}
