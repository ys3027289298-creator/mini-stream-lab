#include "reset.h"
void rs_init(rs_t *s) { s->state = 0; s->count = 0; s->pos = 0; s->in_escape = 0; }
void rs_reset(rs_t *s) {
    /* 复位必须把所有解析状态清回初始态，包括转义标记。 */
    s->state = 0;
    s->count = 0;
    s->pos = 0;
    s->in_escape = 0;
}
