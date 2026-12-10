#include "fixedhdr.h"
int fh_parse(const unsigned char *p, size_t n, fh_t *out) {
    /* 定长头约定为十六字节，当前解析前四字节（type/len 各两字节）。
       长度不足十六（或连四字节都没有）的短包直接拒绝，不越界读。 */
    if (p == 0 || out == 0 || n < 16) return 0;
    out->type = (int)(p[0] | (p[1] << 8));
    out->len = (int)(p[2] | (p[3] << 8));
    return 1;
}
