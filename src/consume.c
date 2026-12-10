#include "consume.h"
void cs_init(cs_t *s, size_t len) { s->len = len; s->pos = 0; }
size_t cs_consume(cs_t *s, size_t n) {
    /* 不能越过剩余长度：请求再多也只吃掉剩下的字节，返回实际消费数。 */
    size_t remain = s->len - s->pos;
    if (n > remain) n = remain;
    s->pos += n;
    return n;
}
