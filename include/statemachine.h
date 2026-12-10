#include <stddef.h>
/* 状态机：三个状态，按字节跳转。 */
typedef enum { SM_IDLE = 0, SM_IN = 1, SM_ESC = 2, SM_END = 3 } sm_state_t;
typedef struct { sm_state_t st; unsigned count; } sm_t;
void sm_init(sm_t *s);
int  sm_feed(sm_t *s, unsigned char c);
