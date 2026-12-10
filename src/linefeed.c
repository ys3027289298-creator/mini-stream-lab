#include "linefeed.h"
#include <string.h>
#include <stdlib.h>

/* ---------- 整块缓冲上的行切分（题面“整块喂”基线） ---------- */

void lf_init(lf_t *s, const char *buf, size_t len) {
    s->buf = buf;
    s->len = len;
    s->pos = 0;
}

long lf_next(lf_t *s, const char **line, size_t *linelen) {
    if (s->pos >= s->len) return -1;
    size_t st = s->pos;
    /* 扫描必须判边界：末行没有换行时停在缓冲末尾，不能冲出缓冲越界读。 */
    while (s->pos < s->len && s->buf[s->pos] != '\n') s->pos++;
    *line = s->buf + st;
    *linelen = s->pos - st;          /* 有换行时不含 '\n'；末行无换行时即到末尾 */
    if (s->pos < s->len) s->pos++;   /* 跳过换行符本身 */
    return (long)st;
}

/* ---------- 任意切块到达的流式行切分 ---------- */

void lf_stream_init(lf_stream_t *s) {
    if (s) {
        s->data = 0;
        s->len = 0;
        s->pos = 0;
        s->line = 0;
        s->linelen = 0;
        s->cap = 0;
        s->lines = 0;
        s->eof = 0;
    }
}

void lf_stream_free(lf_stream_t *s) {
    if (!s) return;
    free(s->data);
    free(s->line);
    lf_stream_init(s);
}

int lf_stream_feed(lf_stream_t *s, const void *p, size_t n) {
    if (!s) return -1;
    if (n == 0) return 0;
    if (p == 0) return -1;
    if (s->len > s->cap || n > s->cap - s->len) {
        size_t nc = s->cap ? s->cap : 64;
        while (nc < s->len + n) {
            if (nc > (size_t)-1 / 2) return -1;
            nc *= 2;
        }
        char *nd = realloc(s->data, nc);
        if (!nd) return -1;
        s->data = nd;
        s->cap = nc;
    }
    memcpy(s->data + s->len, p, n);
    s->len += n;
    return 0;
}

void lf_stream_eof(lf_stream_t *s) {
    if (s) s->eof = 1;
}

static int stream_set_line(lf_stream_t *s, const char *p, size_t n) {
    char *q = realloc(s->line, n + 1);
    if (!q) return -1;
    s->line = q;
    memcpy(s->line, p, n);
    s->line[n] = '\0';
    s->linelen = n;
    return 0;
}

int lf_stream_next(lf_stream_t *s, const char **line, size_t *linelen) {
    if (!s || !line || !linelen) return -1;
    size_t st = s->pos;
    size_t p = st;
    /* 在尚未切分的字节里找下一个换行；严格不越过 s->len。 */
    while (p < s->len && s->data[p] != '\n') p++;

    if (p < s->len) {
        /* 找到换行：[st, p) 是一行（可能是跨块拼接后的残行）。 */
        if (stream_set_line(s, s->data + st, p - st) != 0) return -1;
        s->pos = p + 1;              /* 消费掉换行符 */
        s->lines++;
        *line = s->line;
        *linelen = s->linelen;
        return 1;
    }

    /* 剩余字节里没有换行：若已 EOF，末尾残行也算最后一行。 */
    if (s->eof && s->pos < s->len) {
        if (stream_set_line(s, s->data + st, s->len - st) != 0) return -1;
        s->pos = s->len;
        s->lines++;
        *line = s->line;
        *linelen = s->linelen;
        return 1;
    }
    return 0;
}
