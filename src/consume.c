#include "consume.h"
void cs_init(cs_t *s, size_t len) { s->len = len; s->pos = 0; }
size_t cs_consume(cs_t *s, size_t n) {
    /* 消费不能越过缓冲末尾：请求量超过剩余时只吃掉剩余部分。 */
    size_t avail = s->len - s->pos;
    if (n > avail) n = avail;
    s->pos += n;
    return n;
}
