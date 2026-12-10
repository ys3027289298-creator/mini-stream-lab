#include <string.h>
#include "crossblock.h"

size_t cb_join(const cb_t *s, char *out, size_t cap) {
    size_t k = 0;
    for (size_t i = 0; i < s->alen && k < cap; i++) out[k++] = s->a[i];
    for (size_t i = 0; i < s->blen && k < cap; i++) out[k++] = s->b[i];
    return k;
}

void cb_asm_init(cb_asm_t *s, size_t reclen) {
    s->clen = 0;
    s->reclen = reclen;
}

size_t cb_feed(cb_asm_t *s, const unsigned char *blk, size_t blen,
               cb_record_fn fn, void *ctx) {
    size_t emitted = 0;

    /* 先把上一块留下的零头和本块拼到 carry 里，再统一按记录切。 */
    if (s->clen > 0) {
        size_t take = s->reclen - s->clen;
        if (take > blen) take = blen;
        memcpy(s->carry + s->clen, blk, take);
        s->clen += take;
        blk += take;
        blen -= take;

        if (s->clen == s->reclen) {
            fn(ctx, s->carry, s->reclen);
            emitted++;
            s->clen = 0;
        } else {
            /* 整块都填进零头仍不足一条记录，等下一块。 */
            return emitted;
        }
    }

    /* 零头已清空，本块内部按记录长度整切。 */
    while (blen >= s->reclen) {
        fn(ctx, blk, s->reclen);
        emitted++;
        blk += s->reclen;
        blen -= s->reclen;
    }

    /* 块尾不足一条记录的零头留给下一块。 */
    if (blen > 0) {
        memcpy(s->carry, blk, blen);
        s->clen = blen;
    }
    return emitted;
}

size_t cb_flush(cb_asm_t *s, cb_record_fn fn, void *ctx) {
    if (s->clen == 0) return 0;
    fn(ctx, s->carry, s->clen);
    size_t n = 1;
    s->clen = 0;
    return n;
}
