#include <stdio.h>
#include <string.h>
#include "chunked.h"
int main(void) {
    const char *b = "A\r\n0123456789\r\n0\r\n";
    ck_t s;
    ck_init(&s, b, strlen(b));
    const char *d; size_t n = 0;
    int got = ck_next(&s, &d, &n);
    printf("chunked: got=%d len=%zu (expect 10, A is hex 10)\n", got, n);
    if (!(got && n == 10)) { printf("chunked: FAIL 大写十六进制长度没解析\n"); return 1; }
    return 0;
}
