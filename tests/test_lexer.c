#include <stdio.h>
#include <string.h>
#include "lexer.h"
int main(void) {
    const char *buf = "a + b*c d";
    lx_t s;
    lx_init(&s, buf, strlen(buf));
    const char *t; size_t n;
    long o;
    int cnt = 0;
    while ((o = lx_next(&s, &t, &n)) >= 0) { printf("lexer: off=%ld len=%zu\n", o, n); cnt++; }
    printf("lexer: tokens %d (expect 5: a + b * c ... or 7)\n", cnt);
    if (cnt != 5) { printf("lexer: FAIL token 数不对\n"); return 1; }
    return 0;
}
