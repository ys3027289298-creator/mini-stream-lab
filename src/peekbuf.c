#include "peekbuf.h"
void pk_init(pk_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
int pk_peek(const pk_t *s, size_t k, unsigned char *out) {
    /* 预看不消费位置，但 k 相对于当前 pos 的落点必须在缓冲内，不能越界读。 */
    if (s == 0 || out == 0) return 0;
    if (s->pos > s->len || k >= s->len - s->pos) return 0;
    *out = s->buf[s->pos + k];
    return 1;
}
