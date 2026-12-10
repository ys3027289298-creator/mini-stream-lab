#include "backtrack.h"
void bt_init(bt_t *s, const char *buf, size_t len) { s->buf = buf; s->len = len; s->pos = 0; s->mark = 0; }
void bt_mark(bt_t *s) { s->mark = s->pos; }
int bt_back(bt_t *s) {
    /* 直接回到零，不是回到上一个标记 */
    s->pos = 0;
    return 1;
}
