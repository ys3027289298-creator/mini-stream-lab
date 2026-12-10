#include <string.h>
#include "utf8dec.h"

/* 内部状态：当前序列在当前缓冲里还缺字节（只在整块游标末尾出现）。 */
#define U8_NEED_MORE 6

/* 合法首字节对应的序列总长度；不能开头的字节返回 0。
   0x80-0xBF 是裸续字节，0xC0/0xC1 是过长两字节编码的首字节，
   0xF5-0xFF 是旧版五/六字节首字节或非法值，都按非法首字节处理。 */
static size_t u8_lead_len(unsigned char c) {
    if (c < 0x80) return 1;
    if (c >= 0xC2 && c <= 0xDF) return 2;
    if (c >= 0xE0 && c <= 0xEF) return 3;
    if (c >= 0xF0 && c <= 0xF4) return 4;
    return 0;
}

static int u8_is_cont(unsigned char c) { return (c & 0xC0) == 0x80; }

static uint32_t u8_lead_mask(size_t total) {
    return total == 2 ? 0x1Fu : total == 3 ? 0x0Fu : 0x07u;
}

/* 完整序列的范围合法性检查。 */
static int u8_validate(unsigned char lead, uint32_t v) {
    size_t total = u8_lead_len(lead);
    if (total == 3 && lead == 0xE0 && (v >> 6) < 0x20) return U8_OVERLONG; /* 第二字节 < A0 */
    if (total == 4 && lead == 0xF0 && (v >> 12) < 0x10) return U8_OVERLONG;  /* 第二字节 < 90 */
    if (v >= 0xD800u && v <= 0xDFFFu) return U8_SURROGATE;
    if (v > 0x10FFFFu) return U8_TOO_LARGE;
    return U8_OK;
}

/* 解码 p[0..n) 处的一个序列，所有访问都先过边界检查。
   恢复口径与增量状态机完全一致：
   - 非法首字节：一个 BAD_LEAD 事件，只前进 1；
   - 续字节在第 i 个位置坏掉：一个 BAD_CONT 事件，前进 i
     （吃掉首字节和坏字节之前的有效续字节），坏字节留下次重判；
   - 已到字节全是合法续字节但不足总长：返回 U8_NEED_MORE，
     *cp 为当前已拼值，由调用方决定继续等下一块还是按残尾报错。 */
static int u8_decode_at(const unsigned char *p, size_t n, uint32_t *cp,
                       size_t *consumed, size_t *need) {
    unsigned char c = p[0];
    size_t total = u8_lead_len(c);

    if (total == 0) {
        *cp = c;
        *consumed = 1;
        return U8_BAD_LEAD;
    }

    uint32_t v = (total == 1) ? c : (uint32_t)(c & u8_lead_mask(total));
    size_t have = (n < total) ? n : total;
    for (size_t i = 1; i < have; i++) {
        if (!u8_is_cont(p[i])) {
            *cp = v;
            *consumed = i;
            return U8_BAD_CONT;
        }
        v = (v << 6) | (uint32_t)(p[i] & 0x3F);
    }

    if (n < total) {
        *cp = v;
        if (need) *need = total;
        return U8_NEED_MORE;
    }

    *cp = v;
    *consumed = total;
    return u8_validate(c, v);
}

void u8_init(u8_t *s, const unsigned char *buf, size_t len) {
    s->buf = buf;
    s->len = len;
    s->pos = 0;
    s->status = U8_OK;
    s->bad_lead = 0;
    s->invalid = 0;
    s->surrogate = 0;
}

int u8_step(u8_t *s, uint32_t *cp) {
    if (s->pos >= s->len) {
        s->status = U8_END;
        return U8_END;
    }

    size_t consumed = 0;
    int st = u8_decode_at(s->buf + s->pos, s->len - s->pos, cp, &consumed, NULL);
    if (st == U8_NEED_MORE) {
        /* 整块缓冲末尾的残尾：按非法续字节交出，并走到缓冲末尾。 */
        st = U8_BAD_CONT;
        consumed = s->len - s->pos;
    }

    s->pos += consumed;
    s->status = st;
    if (st == U8_BAD_LEAD) s->bad_lead++;
    if (st != U8_OK) s->invalid++;
    if (st == U8_SURROGATE) s->surrogate++;
    return st;
}

long u8_next(u8_t *s, uint32_t *cp) {
    long off = (long)s->pos;
    int st = u8_step(s, cp);
    if (st == U8_END) return -1;
    return off;
}

/* ---- 增量流解码器：逐字节状态机，跨块只保留序列解析状态 ---- */

void u8_stream_init(u8stream_t *st) { memset(st, 0, sizeof(*st)); }

static size_t u8_emit(u8stream_t *st, u8_event_fn fn, void *ctx,
                      uint32_t cp, int status, size_t off) {
    st->events++;
    if (status == U8_OK) {
        st->ok++;
    } else {
        st->invalid++;
        if (status == U8_BAD_LEAD) st->bad_lead++;
        if (status == U8_SURROGATE) st->surrogate++;
    }
    if (fn) fn(ctx, cp, status, off);
    return 1;
}

/* 处理一个字节；坏续字节触发残序列事件后，把同一字节按新首字节重判，
   严格保持字节顺序。 */
static void u8_sm_byte(u8stream_t *st, unsigned char b, size_t off,
                      u8_event_fn fn, void *ctx, size_t *fired) {
    for (;;) {
        if (st->lead == 0) {
            if (b < 0x80) {
                *fired += u8_emit(st, fn, ctx, b, U8_OK, off);
                return;
            }
            size_t total = u8_lead_len(b);
            if (total == 0) {
                *fired += u8_emit(st, fn, ctx, b, U8_BAD_LEAD, off);
                return;
            }
            st->lead = b;
            st->want = (unsigned char)total;
            st->got = 1;
            st->cp = (uint32_t)(b & u8_lead_mask(total));
            st->seq_off = off;
            return;
        }

        if (!u8_is_cont(b)) {
            /* 当前序列在这个坏续字节处截断：先交残序列事件，
               已收的有效字节拼出的 cp 与整块核心口径一致。 */
            *fired += u8_emit(st, fn, ctx, st->cp, U8_BAD_CONT, st->seq_off);
            st->lead = 0;
            st->want = 0;
            st->got = 0;
            st->cp = 0;
            /* 坏字节本身留在此偏移重新当首字节处理。 */
            continue;
        }

        st->cp = (st->cp << 6) | (uint32_t)(b & 0x3F);
        st->got++;
        if (st->got != st->want) return;

        int status = u8_validate(st->lead, st->cp);
        *fired += u8_emit(st, fn, ctx, st->cp, status, st->seq_off);
        st->lead = 0;
        st->want = 0;
        st->got = 0;
        st->cp = 0;
        return;
    }
}

size_t u8_stream_feed(u8stream_t *st, const unsigned char *blk, size_t n,
                      u8_event_fn fn, void *ctx) {
    size_t fired = 0;
    for (size_t i = 0; i < n; i++) {
        size_t off = st->total++;
        u8_sm_byte(st, blk[i], off, fn, ctx, &fired);
    }
    return fired;
}

size_t u8_stream_flush(u8stream_t *st, u8_event_fn fn, void *ctx) {
    if (st->lead == 0) return 0;
    size_t off = st->seq_off;
    size_t fired = u8_emit(st, fn, ctx, st->cp, U8_BAD_CONT, off);
    st->lead = 0;
    st->want = 0;
    st->got = 0;
    st->cp = 0;
    return fired;
}
