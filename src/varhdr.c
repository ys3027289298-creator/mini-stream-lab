#include "varhdr.h"

int vh_parse(const unsigned char *p, size_t n, vh_t *out) {
    unsigned long v = 0;
    size_t k = 0;
    out->value = 0;
    out->used = 0;
    /* 64 位（或当前 unsigned long 宽度）LEB128 最多需要的字节数。 */
    size_t max_bytes = (sizeof(unsigned long) * 8 + 6) / 7;
    for (;;) {
        if (k >= n) return 0;
        unsigned char b = p[k];
        unsigned shift = (unsigned)(7 * k);
        if (shift >= sizeof(unsigned long) * 8 || k >= max_bytes) return 0;
        v |= (unsigned long)(b & 0x7F) << shift;
        k++;
        if (!(b & 0x80)) break;
    }
    out->value = v;
    out->used = k;
    return 1;
}
