#include "backtrack.h"
void bt_init(bt_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; s->mark = 0; }
void bt_mark(bt_t *s) { s->mark = s->pos; }
int bt_back(bt_t *s) {
    /* 退回到上一次标记的位置，而不是一律回到零。 */
    s->pos = s->mark;
    return 1;
}
