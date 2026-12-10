#include "utf8dec.h"

void u8_init(u8_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }

long u8_next(u8_t *s, uint32_t *cp) {
    if (s->pos >= s->len) return -1;
    unsigned char c = s->buf[s->pos];
    long off = (long)s->pos;
    if (c < 0x80) { *cp = c; s->pos += 1; return off; }

    size_t need;
    uint32_t v;
    if ((c & 0xE0) == 0xC0) { need = 2; v = (uint32_t)(c & 0x1F); }
    else if ((c & 0xF0) == 0xE0) { need = 3; v = (uint32_t)(c & 0x0F); }
    else if ((c & 0xF8) == 0xF0) { need = 4; v = (uint32_t)(c & 0x07); }
    else {
        /* 非法首字节：跳过一个字节并给出替换码点，不按多字节序列硬解。 */
        *cp = 0xFFFD;
        s->pos += 1;
        return off;
    }
    if (s->pos + need > s->len) {
        /* 序列被截断：不再读越界字节。 */
        *cp = 0xFFFD;
        s->pos = s->len;
        return off;
    }
    for (size_t i = 1; i < need; i++) {
        unsigned char d = s->buf[s->pos + i];
        if ((d & 0xC0) != 0x80) {
            *cp = 0xFFFD;
            s->pos += 1;
            return off;
        }
        v = (v << 6) | (uint32_t)(d & 0x3F);
    }
    *cp = v;
    s->pos += need;
    return off;
}
