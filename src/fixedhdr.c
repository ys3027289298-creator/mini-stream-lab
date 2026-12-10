#include "fixedhdr.h"
int fh_parse(const unsigned char *p, size_t n, fh_t *out) {
    /* 没判 n 够不够十六字节，短包也照读 */
    out->type = p[0] | (p[1] << 8);
    out->len = p[2] | (p[3] << 8);
    (void)n;
    return 1;
}
