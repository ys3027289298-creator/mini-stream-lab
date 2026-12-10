#include "fixedhdr.h"

int fh_parse(const unsigned char *p, size_t n, fh_t *out) {
    if (p == 0 || out == 0) return 0;
    /* 定长头约定为十六字节，前四字节是 type(两字节) 与 len(两字节)。
     * 长度不足的短包直接拒绝并清零输出，绝不能照声明去读 p[0..3] 越界。 */
    if (n < 16) {
        out->type = 0;
        out->len = 0;
        return 0;
    }
    out->type = (int)(p[0] | (p[1] << 8));
    out->len  = (int)(p[2] | (p[3] << 8));
    return 1;
}
