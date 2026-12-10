#include <stddef.h>
/* 预看：不消费地看一眼后续字节。 */
typedef struct { const unsigned char *buf; size_t len; size_t pos; } pk_t;
void pk_init(pk_t *s, const unsigned char *buf, size_t len);
int  pk_peek(const pk_t *s, size_t k, unsigned char *out);
