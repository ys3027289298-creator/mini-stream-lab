#include "varhdr.h"
int vh_parse(const unsigned char *p, size_t n, vh_t *out) {
    unsigned long v = 0;
    size_t k = 0;
    /* 续位移位没有上限，超过十字节就溢出 */
    for (;;) {
        if (k >= n) return 0;
        v |= (unsigned long)(p[k] & 0x7F) << (7 * k);
        k++;
        if (!(p[k-1] & 0x80)) break;
    }
    out->value = v;
    out->used = k;
    return 1;
}
