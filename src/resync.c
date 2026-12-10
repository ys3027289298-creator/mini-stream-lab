#include "resync.h"
void rs2_init(rs2_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
long rs2_find_magic(rs2_t *s, unsigned char m0, unsigned char m1) {
    while (s->pos < s->len) {
        /* 魔数是两个字节，必须两个都比对；只比首字节会把单字节巧合当成同步点。 */
        if (s->buf[s->pos] == m0 && s->pos + 1 < s->len &&
            s->buf[s->pos + 1] == m1) {
            long r = (long)s->pos;
            s->pos++;
            return r;
        }
        s->pos++;
    }
    return -1;
}
