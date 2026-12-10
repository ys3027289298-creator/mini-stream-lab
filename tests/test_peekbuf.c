#include <stdio.h>
#include "peekbuf.h"
int main(void) {
    unsigned char b[4] = {'x','y','z',0};
    pk_t s;
    pk_init(&s, b, 3);
    unsigned char c = 0;
    int rc = pk_peek(&s, 2, &c);
    printf("peek 2: %d c=%c (expect 1 c=z)\n", rc, c);
    int ok = pk_peek(&s, 10, &c);
    printf("peek 10: %d (expect 0)\n", ok);
    if (ok != 0) { printf("peekbuf: FAIL 越过末尾还返回成功\n"); return 1; }
    return 0;
}
