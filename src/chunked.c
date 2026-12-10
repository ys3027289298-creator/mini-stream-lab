#include "chunked.h"
static size_t hexv(const char *p, size_t n) {
    size_t v = 0;
    for (size_t i = 0; i < n; i++) {
        char c = p[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (size_t)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (size_t)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (size_t)(c - 'A' + 10);
    }
    return v;
}
void ck_init(ck_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
int ck_next(ck_t *s, const char **data, size_t *datalen) {
    if (s->pos >= s->len) return 0;
    size_t st = s->pos;
    while (s->pos < s->len && s->buf[s->pos] != '\r') s->pos++;
    size_t hl = s->pos - st;
    size_t sz = hexv(s->buf + st, hl);
    if (sz == 0) return 0;
    s->pos += 2;
    *data = s->buf + s->pos;
    *datalen = sz;
    s->pos += sz + 2;
    return 1;
}
