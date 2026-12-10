#include <stddef.h>
/* 变长头：每个字节七位，最高位是续位。 */
typedef struct { unsigned long value; size_t used; } vh_t;
int vh_parse(const unsigned char *p, size_t n, vh_t *out);
