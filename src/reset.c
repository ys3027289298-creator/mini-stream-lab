#include "reset.h"
void rs_init(rs_t *s) { s->state = 0; s->count = 0; s->pos = 0; s->in_escape = 0; }
void rs_reset(rs_t *s) {
    /* 复位要把解析器清回初始态，转义标记也不能漏，否则复位后仍停在转义里。 */
    s->state = 0;
    s->count = 0;
    s->pos = 0;
    s->in_escape = 0;
}
