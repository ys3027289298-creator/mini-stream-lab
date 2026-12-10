#include "resync.h"
void rs2_init(rs2_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
long rs2_find_magic(rs2_t *s, unsigned char m0, unsigned char m1) {
    while (s->pos < s->len) {
        /* 找魔数时只比了第一个字节，第二个没比 */
        if (s->buf[s->pos] == m0) { long r = (long)s->pos; s->pos++; return r; }
        s->pos++;
    }
    return -1;
}
