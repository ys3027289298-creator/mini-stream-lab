#include "unescape.h"
size_t unescape(const char *in, size_t n, char *out, size_t cap) {
    size_t k = 0, i = 0;
    while (i < n) {
        if (in[i] == '\\' && i + 1 < n) {
            /* 末尾一个孤立反斜杠时 i+1 越界，但这里只判了 i+1 < n */
            out[k++] = in[i + 1];
            i += 2;
        } else {
            out[k++] = in[i++];
        }
        if (k >= cap) break;
    }
    return k;
}
