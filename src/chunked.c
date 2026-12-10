#include "chunked.h"

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;  /* 大写十六进制 */
    return -1;
}

static size_t hexv(const char *p, size_t n) {
    size_t v = 0;
    for (size_t i = 0; i < n; i++) {
        int d = hex_digit(p[i]);
        if (d < 0) return 0;
        v = (v << 4) | (size_t)d;
    }
    return v;
}

void ck_init(ck_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }

int ck_next(ck_t *s, const char **data, size_t *datalen) {
    if (s->pos >= s->len) return 0;
    size_t st = s->pos;
    while (s->pos < s->len && s->buf[s->pos] != '\r') s->pos++;
    if (s->pos >= s->len) return 0;               /* 长度行缺少 CR */
    size_t hl = s->pos - st;
    size_t sz = hexv(s->buf + st, hl);
    if (sz == 0) return 0;                        /* 0 长度块是结束标记 */
    if (s->pos + 2 > s->len) return 0;            /* 长度行后的 CRLF 不完整 */
    s->pos += 2;
    if (sz > s->len - s->pos) return 0;           /* 块体被截断 */
    *data = s->buf + s->pos;
    *datalen = sz;
    s->pos += sz;
    if (s->pos + 2 <= s->len &&
        s->buf[s->pos] == '\r' && s->buf[s->pos + 1] == '\n') {
        s->pos += 2;
    }
    return 1;
}
