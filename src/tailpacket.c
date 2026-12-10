#include "tailpacket.h"

void tp_init(tp_t *s, const unsigned char *buf, size_t len) {
    s->buf = buf; s->len = len; s->pos = 0; s->done = 0;
}

int tp_next(tp_t *s, const unsigned char **pay, size_t *paylen, int *partial) {
    /* 连两字节长度头都凑不齐：没有完整包，尾包流程结束。 */
    if (s->done || s->pos + 2 > s->len) { s->done = 1; return 0; }
    unsigned h = (unsigned)s->buf[s->pos] | ((unsigned)s->buf[s->pos + 1] << 8);
    s->pos += 2;
    size_t remain = s->len - s->pos;
    int is_partial = (h > remain);   /* 长度头声称的负载比剩余字节多：尾包不完整 */
    *pay = s->buf + s->pos;
    *paylen = is_partial ? remain : h;
    *partial = is_partial;            /* 不能永远报 0，调用方要靠它识别半截尾包 */
    s->pos += is_partial ? remain : h;
    if (s->pos >= s->len) s->done = 1;
    return 1;
}
