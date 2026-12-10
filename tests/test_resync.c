#include <stdio.h>
#include "resync.h"
int main(void) {
    unsigned char b[] = {0, 0xAA, 1, 0xAA, 0xBB, 2};
    rs2_t s;
    rs2_init(&s, b, sizeof b);
    long off = rs2_find_magic(&s, 0xAA, 0xBB);
    printf("resync: first magic at %ld (expect 3)\n", off);
    if (off != 3) { printf("resync: FAIL 只比了第一个字节\n"); return 1; }
    return 0;
}
