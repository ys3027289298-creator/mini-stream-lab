#include "halftag.h"

size_t ht_feed(ht_t *s, const char *p, size_t n, char *out, size_t cap) {
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        if (p[i] == '<') { s->in_tag = 1; continue; }
        if (p[i] == '>') { s->in_tag = 0; continue; }
        /* 位于 '<' 与 '>' 之间的是标签内容，不是正文，不能输出。 */
        if (!s->in_tag && k < cap) out[k++] = p[i];
    }
    return k;
}
