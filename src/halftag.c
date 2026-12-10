#include "halftag.h"
size_t ht_feed(ht_t *s, const char *p, size_t n, char *out, size_t cap) {
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        if (p[i] == '<') { s->in_tag = 1; continue; }
        if (p[i] == '>') { s->in_tag = 0; continue; }
        /* 标签里的内容也当正文输出了 */
        if (k < cap) out[k++] = p[i];
    }
    return k;
}
