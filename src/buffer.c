#include "buffer.h"
#include <string.h>
void bf_init(bf_t *s) { s->head = 0; s->tail = 0; }
size_t bf_append(bf_t *s, const void *p, size_t n) {
    const unsigned char *q = (const unsigned char *)p;
    size_t k = 0;
    while (k < n) {
        /* 满了判断写成 head - tail >= BF + 1，多放一个字节越界 */
        if (s->tail - s->head >= BF) break;
        s->b[s->tail % BF] = q[k++];
        s->tail++;
    }
    return k;
}
size_t bf_take(bf_t *s, void *out, size_t n) {
    unsigned char *o = (unsigned char *)out;
    size_t k = 0;
    while (k < n && s->head < s->tail) { o[k++] = s->b[s->head % BF]; s->head++; }
    return k;
}
