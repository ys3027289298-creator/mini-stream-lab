#include "framesplit.h"
#include <stdlib.h>
#include <string.h>

void fs_init(fs_t *s, const unsigned char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }

static unsigned fs_read_hdr(const unsigned char *p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8)
         | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

long fs_next(fs_t *s, const unsigned char **pay, size_t *paylen) {
    if (s == 0 || pay == 0 || paylen == 0) return -1;
    *pay = 0;
    *paylen = 0;
    /* 四字节长度头本身都不够：没有完整帧可切。 */
    if (s->pos + 4 > s->len) return -1;
    unsigned h = fs_read_hdr(s->buf + s->pos);
    long off = (long)s->pos;
    /* 长度头说了算不行：声明的负载必须真的在缓冲里，否则就是截断帧。 */
    if ((size_t)h > s->len - (s->pos + 4)) return -1;
    s->pos += 4;
    *pay = s->buf + s->pos;
    *paylen = (size_t)h;
    s->pos += h;
    return off;
}

void fs_rx_init(fs_rx_t *r) {
    if (r == 0) return;
    memset(r, 0, sizeof *r);
}

void fs_rx_free(fs_rx_t *r) {
    if (r == 0) return;
    free(r->data);
    memset(r, 0, sizeof *r);
}

int fs_rx_feed(fs_rx_t *r, const void *p, size_t n) {
    if (r == 0 || (n != 0 && p == 0)) return -1;
    if (n == 0) return 0;
    /* 已消费的前缀压缩掉，让未消费字节始终从 data[0] 开始。 */
    if (r->pos > 0) {
        memmove(r->data, r->data + r->pos, r->len - r->pos);
        r->len -= r->pos;
        r->pos = 0;
    }
    if (n > (size_t)-1 - r->len) return -1;
    if (r->len + n > r->cap) {
        size_t nc = r->cap ? r->cap : 64;
        while (nc < r->len + n) {
            if (nc > (size_t)-1 / 2) return -1;
            nc *= 2;
        }
        unsigned char *nd = realloc(r->data, nc);
        if (nd == 0) return -1;
        r->data = nd;
        r->cap = nc;
    }
    memcpy(r->data + r->len, p, n);
    r->len += n;
    return 0;
}

void fs_rx_eof(fs_rx_t *r) {
    if (r != 0) r->eof = 1;
}

int fs_rx_next(fs_rx_t *r, const unsigned char **pay, size_t *paylen) {
    if (r == 0 || pay == 0 || paylen == 0) return -1;
    *pay = 0;
    *paylen = 0;
    if (r->dead) return 0;

    for (;;) {
        size_t avail = r->len - r->pos;
        if (avail < 4) {
            /* 连长度头都没凑齐：还有字节要来就继续等；EOF 则是截断头。 */
            if (r->eof && avail > 0) { r->truncated++; r->dead = 1; }
            return 0;
        }
        unsigned h = fs_read_hdr(r->data + r->pos);
        if (h == 0) {
            /* 长度头为零：跳过这个空帧，继续切后面的帧。 */
            r->pos += 4;
            r->zero_skipped++;
            continue;
        }
        if ((size_t)h > avail - 4) {
            /* 负载没凑齐：未 EOF 时等下一块；EOF 即截断帧，拒收且永不交付。 */
            if (r->eof) { r->truncated++; r->dead = 1; }
            return 0;
        }
        *pay = r->data + r->pos + 4;
        *paylen = (size_t)h;
        r->pos += 4 + (size_t)h;
        r->frames++;
        r->delivered_bytes += 4 + (size_t)h;
        return 1;
    }
}
