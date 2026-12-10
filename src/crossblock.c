#include "crossblock.h"
size_t cb_join(const cb_t *s, char *out, size_t cap) {
    size_t k = 0;
    /* 记录被切在两个块里时，两块都要按顺序拼进输出；容量不足时截断。 */
    for (size_t i = 0; i < s->alen && k < cap; i++) out[k++] = s->a[i];
    for (size_t i = 0; i < s->blen && k < cap; i++) out[k++] = s->b[i];
    return k;
}
