#include "utf8dec.h"

void u8_init(u8_t *s, const unsigned char *buf, size_t len) {
    s->buf = buf;
    s->len = len;
    s->pos = 0;
}

long u8_next(u8_t *s, uint32_t *cp) {
    if (s->pos >= s->len) return -1;
    long off = (long)s->pos;
    unsigned char c = s->buf[s->pos];
    size_t need;
    uint32_t v;

    if (c < 0x80) {                       /* 1 字节 ASCII */
        *cp = c;
        s->pos += 1;
        return off;
    } else if ((c & 0xE0) == 0xC0) {      /* 2 字节：110xxxxx */
        need = 2;
        v = (uint32_t)(c & 0x1F);
    } else if ((c & 0xF0) == 0xE0) {      /* 3 字节：1110xxxx */
        need = 3;
        v = (uint32_t)(c & 0x0F);
    } else if ((c & 0xF8) == 0xF0) {      /* 4 字节：11110xxx */
        need = 4;
        v = (uint32_t)(c & 0x07);
    } else {
        /* 非法首字节（裸续字节 0x80/0xBF 等）：只跳过这一个字节，
         * 不当成多字节序列的开头，也不越界读后续。 */
        *cp = 0xFFFDu;
        s->pos += 1;
        return off;
    }

    /* 完整序列所需字节超出缓冲：残尾无法解码，停在末尾并报告结束。 */
    if (s->pos + need > s->len) {
        s->pos = s->len;
        return -1;
    }
    for (size_t i = 1; i < need; i++) {
        unsigned char cc = s->buf[s->pos + i];
        if ((cc & 0xC0) != 0x80) {
            /* 续字节位不对：坏序列，只消费首字节，保证后续对齐。 */
            *cp = 0xFFFDu;
            s->pos += 1;
            return off;
        }
        v = (v << 6) | (uint32_t)(cc & 0x3F);
    }
    *cp = v;
    s->pos += need;
    return off;
}
