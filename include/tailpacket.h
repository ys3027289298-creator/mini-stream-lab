#include <stddef.h>
/* 尾包：最后一个包可能不完整。 */
typedef struct { const unsigned char *buf; size_t len; size_t pos; int done; } tp_t;
void tp_init(tp_t *s, const unsigned char *buf, size_t len);
int  tp_next(tp_t *s, const unsigned char **pay, size_t *paylen, int *partial);
