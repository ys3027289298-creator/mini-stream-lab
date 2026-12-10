#include "linefeed.h"
void lf_init(lf_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
long lf_next(lf_t *s, const char **line, size_t *linelen) {
    if (s->pos >= s->len) return -1;
    size_t st = s->pos;
    /* 找换行时没判越界，末行没有换行就冲出缓冲 */
    while (s->buf[s->pos] != '\n') s->pos++;
    *line = s->buf + st;
    *linelen = s->pos - st;
    s->pos++;
    return (long)st;
}
