#include "resync.h"
void rs2_init(rs2_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
long rs2_find_magic(rs2_t *s, unsigned char m0, unsigned char m1) {
    while (s->pos < s->len) {
        /* 两字节魔数必须两个字节都相等，且第二个字节在缓冲内。 */
        if (s->pos + 1 < s->len &&
            s->buf[s->pos] == m0 && s->buf[s->pos + 1] == m1) {
            long r = (long)s->pos;
            s->pos += 2;
            return r;
        }
        s->pos++;
    }
    return -1;
}
