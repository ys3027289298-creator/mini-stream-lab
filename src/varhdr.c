#include "varhdr.h"

int vh_parse(const unsigned char *p, size_t n, vh_t *out) {
    unsigned long v = 0;
    size_t k = 0;
    if (p == 0 || out == 0) return 0;
    out->value = 0;
    out->used = 0;
    /* unsigned long 宽度下 LEB128 最多需要的字节数（64 位时为 10）。 */
    size_t max_bytes = (sizeof(unsigned long) * 8 + 6) / 7;
    for (;;) {
        if (k >= n) return 0;
        unsigned char b = p[k];
        unsigned shift = (unsigned)(7u * k);
        /* 超过宽度的续位会让移位未定义；超长编码直接判失败，不溢出。 */
        if (k >= max_bytes || shift >= sizeof(unsigned long) * 8u) return 0;
        v |= (unsigned long)(b & 0x7Fu) << shift;
        k++;
        if (!(b & 0x80u)) break;          /* 最高位为 0：最后一个字节 */
    }
    out->value = v;
    out->used = k;
    return 1;
}
