#include <stdio.h>
#include <string.h>
#include "lexer.h"
int main(void) {
    const char *buf = "a + b*c d";
    lx_t s;
    lx_init(&s, buf, strlen(buf));
    const char *t; size_t n;
    long o;
    /* 切分规则：空白分隔；字母数字下划线串是一个词；每个符号单独成 token。
       "a + b*c d" 的正确序列是 a / + / b / * / c / d，共 6 个。 */
    const char *want[] = { "a", "+", "b", "*", "c", "d" };
    int cnt = 0, bad = 0;
    while ((o = lx_next(&s, &t, &n)) >= 0) {
        printf("lexer: off=%ld len=%zu token=%.*s\n", o, n, (int)n, t);
        if (cnt >= (int)(sizeof want / sizeof want[0]) ||
            n != strlen(want[cnt]) || memcmp(t, want[cnt], n) != 0) {
            printf("lexer: FAIL token #%d mismatch (want %s)\n", cnt,
                   cnt < 6 ? want[cnt] : "<none>");
            bad = 1;
        }
        cnt++;
    }
    printf("lexer: tokens %d (expect 6: a + b * c d)\n", cnt);
    if (cnt != 6 || bad) { printf("lexer: FAIL token 数不对或内容错\n"); return 1; }
    return 0;
}
