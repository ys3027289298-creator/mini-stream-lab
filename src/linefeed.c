#include "linefeed.h"
void lf_init(lf_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
long lf_next(lf_t *s, const char **line, size_t *linelen) {
    if (s->pos >= s->len) return -1;
    size_t st = s->pos;
    /* 有换行就切到换行前；末行没有换行时取到缓冲末尾，扫描不越界。 */
    while (s->pos < s->len && s->buf[s->pos] != '\n') s->pos++;
    *line = s->buf + st;
    *linelen = s->pos - st;
    if (s->pos < s->len) s->pos++;  /* 跳过换行符本身 */
    return (long)st;
}
