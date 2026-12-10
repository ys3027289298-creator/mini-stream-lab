#include <stddef.h>
/* 词法：按空白与符号切 token。 */
typedef struct { const char *buf; size_t len; size_t pos; } lx_t;
void lx_init(lx_t *s, const char *buf, size_t len);
long lx_next(lx_t *s, const char **tok, size_t *toklen);
