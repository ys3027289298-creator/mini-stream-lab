#include "backtrack.h"
void bt_init(bt_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; s->mark = 0; }
void bt_mark(bt_t *s) { s->mark = s->pos; }
int bt_back(bt_t *s) {
    /* 回溯要退回到最近一次 bt_mark 记下的位置，而不是无条件回到零。 */
    s->pos = s->mark;
    return 1;
}
