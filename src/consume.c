#include "consume.h"
void cs_init(cs_t *s, size_t len) { s->len = len; s->pos = 0; }
size_t cs_consume(cs_t *s, size_t n) {
    /* 没判 n 超过剩余，pos 越过 len */
    s->pos += n;
    return n;
}
