#include "nested.h"

int nested_depth(const char *s, size_t n, int *maxd) {
    /* 三种括号各认各的，用栈按类型配对：
     * 遇到开括号压栈并加深；遇到闭括号必须与栈顶同型，
     * 错配或多余闭包立即返回 -1；全部处理完返回剩余嵌套深度。 */
    char stack[64];
    size_t sp = 0;
    int d = 0, m = 0;
    for (size_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '(' || c == '[' || c == '{') {
            if (sp >= sizeof stack) { *maxd = m; return -1; }
            stack[sp++] = c;
            d++;
            if (d > m) m = d;
        } else if (c == ')' || c == ']' || c == '}') {
            char want = (c == ')') ? '(' : (c == ']') ? '[' : '{';
            if (sp == 0 || stack[sp - 1] != want) {
                *maxd = m;
                return -1;  /* 错配，例如 "(]" */
            }
            sp--;
            d--;
        }
    }
    *maxd = m;
    return d;  /* 全部正确闭合时为 0；有未闭合开括号时为剩余深度 */
}
