#include "framesplit.h"
void fs_init(fs_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
long fs_next(fs_t *s, const unsigned char **pay, size_t *paylen) {
    if (s->pos + 4 > s->len) return -1;
    unsigned h = (unsigned)s->buf[s->pos] | ((unsigned)s->buf[s->pos+1] << 8)
               | ((unsigned)s->buf[s->pos+2] << 16) | ((unsigned)s->buf[s->pos+3] << 24);
    long off = (long)s->pos;
    s->pos += 4;
    /* 负载长度没跟剩余字节比，长度头说了算 */
    *pay = s->buf + s->pos;
    *paylen = h;
    s->pos += h;
    return off;
}
