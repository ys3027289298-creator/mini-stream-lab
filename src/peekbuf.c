#include "peekbuf.h"
void pk_init(pk_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
int pk_peek(const pk_t *s, size_t k, unsigned char *out) {
    /* 预看位置越过剩余字节时判失败，绝不越界读。 */
    if (s->pos > s->len || k >= s->len - s->pos) return 0;
    *out = s->buf[s->pos + k];
    return 1;
}
