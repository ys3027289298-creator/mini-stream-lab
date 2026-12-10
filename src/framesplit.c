#include "framesplit.h"

void fs_init(fs_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }

long fs_next(fs_t *s, const unsigned char **pay, size_t *paylen) {
    /* 四字节长度头本身都不完整时，没有下一帧。 */
    if (s->pos + 4 > s->len) return -1;
    unsigned h = (unsigned)s->buf[s->pos] | ((unsigned)s->buf[s->pos + 1] << 8)
               | ((unsigned)s->buf[s->pos + 2] << 16) | ((unsigned)s->buf[s->pos + 3] << 24);
    long off = (long)s->pos;
    size_t pay_start = s->pos + 4;
    /* 长度头说了算不行：声明的负载超过剩余字节就是截断帧，返回 -1，
     * 绝不把缓冲尾部不足的字节按整帧交出去。 */
    if (h > s->len - pay_start) return -1;
    s->pos = pay_start;
    *pay = s->buf + s->pos;
    *paylen = h;
    s->pos += h;
    return off;
}
