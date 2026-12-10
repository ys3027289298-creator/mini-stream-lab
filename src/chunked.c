#include "chunked.h"

static int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;  /* 大写十六进制也要认 */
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
    size_t hl = s->pos - st;
    /* 长度行必须以 CRLF 结束，且头本身非空。 */
    if (hl == 0 || s->pos + 2 > s->len ||
        s->buf[s->pos] != '\r' || s->buf[s->pos + 1] != '\n') return 0;
    size_t sz = hexv(s->buf + st, hl);
    if (sz == 0) return 0;  /* 0 长度块是结束标记 */
    size_t data_start = s->pos + 2;
    /* 负载加上结尾 CRLF 必须完整在缓冲内，不能按长度头越界读。 */
    if (data_start + sz + 2 > s->len) return 0;
    s->pos = data_start;
    *data = s->buf + s->pos;
    *datalen = sz;
    s->pos += sz + 2;
    return 1;
}
