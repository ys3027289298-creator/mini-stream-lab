#include "statemachine.h"

#define SM_START_MARK 0x01u  /* 帧开始标记 */
#define SM_END_MARK   0x02u  /* 帧结束标记 */
#define SM_ESC_MARK   0x1Bu  /* 转义引导字节 */

void sm_init(sm_t *s) { s->st = SM_IDLE; s->count = 0; }

int sm_feed(sm_t *s, unsigned char c) {
    switch (s->st) {
    case SM_IDLE:
        if (c == SM_START_MARK) s->st = SM_IN;
        break;
    case SM_IN:
        if (c == SM_END_MARK) {
            s->st = SM_END;          /* 收到结束标记，状态机走到 END */
        } else if (c == SM_ESC_MARK) {
            s->st = SM_ESC;          /* 转义引导，下一字节按字面正文处理 */
        } else {
            s->count++;
        }
        break;
    case SM_ESC:
        s->count++;                  /* 被转义的字节也是正文，计数一次 */
        s->st = SM_IN;
        break;
    case SM_END:
    default:
        /* 结束后不再计数，也不会被后续字节带回 IN。 */
        break;
    }
    return (int)s->st;
}
