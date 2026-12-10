#include "boundary.h"
int bd_is_boundary(const bd_t *b, size_t pos) {
    /* 只看前一个字节是不是换行，pos 为零时越界读到前面 */
    return b->buf[pos - 1] == '\n';
}
