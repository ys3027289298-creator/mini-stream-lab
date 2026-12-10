#include "statemachine.h"
void sm_init(sm_t *s) { s->st = SM_IDLE; s->count = 0; }
int sm_feed(sm_t *s, unsigned char c) {
    switch (s->st) {
    case SM_IDLE: if (c == '\x01') s->st = SM_IN; break;
    case SM_IN:
        /* 进了 SM_IN 之后没有出口，转义字节也不跳 */
        s->count++;
        break;
    case SM_ESC: s->st = SM_IN; break;
    default: break;
    }
    return (int)s->st;
}
