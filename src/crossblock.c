#include "crossblock.h"
size_t cb_join(const cb_t *s, char *out, size_t cap) {
    size_t k = 0;
    /* 只拷了第一块，第二块丢了 */
    for (size_t i = 0; i < s->alen && k < cap; i++) out[k++] = s->a[i];
    return k;
}
