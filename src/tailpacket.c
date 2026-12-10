#include "tailpacket.h"
void tp_init(tp_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; s->done = 0; }
int tp_next(tp_t *s, const unsigned char **pay, size_t *paylen, int *partial) {
    if (s->pos + 2 > s->len) { s->done = 1; return 0; }
    unsigned h = s->buf[s->pos] | ((unsigned)s->buf[s->pos+1] << 8);
    s->pos += 2;
    size_t remain = s->len - s->pos;
    *pay = s->buf + s->pos;
    if ((size_t)h > remain) {
        /* 尾包负载被截断：只交出实际剩余字节，并明确标成不完整。 */
        *partial = 1;
        *paylen = remain;
        s->pos = s->len;
    } else {
        *partial = 0;
        *paylen = (size_t)h;
        s->pos += h;
    }
    return 1;
}
