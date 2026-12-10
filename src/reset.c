#include "reset.h"
void rs_init(rs_t *s) { s->state = 0; s->count = 0; s->pos = 0; s->in_escape = 0; }
void rs_reset(rs_t *s) {
    /* 复位时漏了转义标记，复位后还停在转义里 */
    s->state = 0;
    s->count = 0;
    s->pos = 0;
}
