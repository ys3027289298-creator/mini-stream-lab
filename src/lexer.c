#include "lexer.h"

static int is_sp(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static int is_word(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_';
}

void lx_init(lx_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; }

long lx_next(lx_t *s, const char **tok, size_t *toklen) {
    while (s->pos < s->len && is_sp(s->buf[s->pos])) s->pos++;
    if (s->pos >= s->len) return -1;
    long off = (long)s->pos;
    size_t st = s->pos;
    /* 按空白与符号切：连续的字母/数字/下划线是一个词；
     * 其余每个符号自成一个 token，不再和相邻内容粘成一个。 */
    if (is_word(s->buf[s->pos])) {
        while (s->pos < s->len && is_word(s->buf[s->pos])) s->pos++;
    } else {
        s->pos++;
    }
    *tok = s->buf + st;
    *toklen = s->pos - st;
    return off;
}
