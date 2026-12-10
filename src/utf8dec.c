#include "utf8dec.h"
void u8_init(u8_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
long u8_next(u8_t *s, uint32_t *cp) {
    if (s->pos >= s->len) return -1;
    unsigned char c = s->buf[s->pos];
    long off = (long)s->pos;
    if (c < 0x80) { *cp = c; s->pos += 1; return off; }
    /* 只判了首字节的高位，续字节个数没取对，四字节的当两字节解 */
    if ((c & 0xE0) == 0xC0) { *cp = ((uint32_t)(c & 0x1F) << 6) | (s->buf[s->pos+1] & 0x3F); s->pos += 2; return off; }
    if ((c & 0xF0) == 0xE0) { *cp = ((uint32_t)(c & 0x0F) << 6) | (s->buf[s->pos+1] & 0x3F); s->pos += 2; return off; }
    *cp = ((uint32_t)(c & 0x07) << 6) | (s->buf[s->pos+1] & 0x3F); s->pos += 2;
    return off;
}
