#include <stddef.h>
/* 定长头：十六字节头，前两字节是类型。 */
typedef struct { int type; int len; } fh_t;
int fh_parse(const unsigned char *p, size_t n, fh_t *out);
