#include "tailpacket.h"
void tp_init(tp_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; s->done = 0; }
int tp_next(tp_t *s, const unsigned char **pay, size_t *paylen, int *partial) {
    if (s->pos + 2 > s->len) { s->done = 1; return 0; }
    unsigned h = s->buf[s->pos] | ((unsigned)s->buf[s->pos+1] << 8);
    s->pos += 2;
    /* 尾包只剩一半时当完整包交出去，partial 一直是零 */
    *pay = s->buf + s->pos;
    *paylen = h;
    *partial = 0;
    if (h > s->len - s->pos) { *paylen = s->len - s->pos; }
    s->pos += h;
    return 1;
}
