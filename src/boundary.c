#include "boundary.h"
int bd_is_boundary(const bd_t *b, size_t pos) {
    /* 流的起点本身就是记录边界；其余位置看前一个字节是否为换行。 */
    if (pos == 0) return 1;
    if (pos > b->len) return 0;
    return b->buf[pos - 1] == '\n';
}
