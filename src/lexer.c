#include "lexer.h"
static int is_sp(char c) { return c == ' ' || c == '\t' || c == '\n'; }
void lx_init(lx_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }
long lx_next(lx_t *s, const char **tok, size_t *toklen) {
    while (s->pos < s->len && is_sp(s->buf[s->pos])) s->pos++;
    if (s->pos >= s->len) return -1;
    long off = (long)s->pos;
    size_t st = s->pos;
    /* 切 token 时只判空白，符号没算进去，符号连着内容算一个 */
    while (s->pos < s->len && !is_sp(s->buf[s->pos])) s->pos++;
    *tok = s->buf + st;
    *toklen = s->pos - st;
    return off;
}
