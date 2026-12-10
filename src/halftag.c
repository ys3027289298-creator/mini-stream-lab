#include "halftag.h"
size_t ht_feed(ht_t *s, const char *p, size_t n, char *out, size_t cap) {
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        if (p[i] == '<') { s->in_tag = 1; continue; }
        if (p[i] == '>') { s->in_tag = 0; continue; }
        /* 只有不在标签内部时才作为正文输出；in_tag 跨 feed 保持，
           所以标签正好切在两块中间也不会把标签内容漏成正文。 */
        if (!s->in_tag && k < cap) out[k++] = p[i];
    }
    return k;
}
