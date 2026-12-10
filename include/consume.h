#include <stddef.h>
/* 消费：从缓冲里吃掉 n 个字节。 */
typedef struct { size_t len; size_t pos; } cs_t;
void   cs_init(cs_t *s, size_t len);
size_t cs_consume(cs_t *s, size_t n);
