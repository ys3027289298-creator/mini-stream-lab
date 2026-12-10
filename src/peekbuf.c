#include "peekbuf.h"
void pk_init(pk_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
int pk_peek(const pk_t *s, size_t k, unsigned char *out) {
    /* 预看时没判 k 是否超过剩余，越过末尾也照读 */
    *out = s->buf[s->pos + k];
    return 1;
}
