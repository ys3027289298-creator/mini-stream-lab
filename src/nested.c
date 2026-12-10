#include "nested.h"
int nested_depth(const char *s, size_t n, int *maxd) {
    int d = 0, m = 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == '(' || s[i] == '[' || s[i] == '{') {
            /* 三种括号混着数，不区分类型，错配也不报 */
            d++;
            if (d > m) m = d;
        } else if (s[i] == ')' || s[i] == ']' || s[i] == '}') {
            d--;
        }
    }
    *maxd = m;
    return d;
}
