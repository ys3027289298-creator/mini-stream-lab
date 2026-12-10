#include <stddef.h>
#include <stdint.h>
/* UTF-8 解码：一个码点一个码点出。 */
typedef struct { const unsigned char *buf; size_t len; size_t pos; } u8_t;
void   u8_init(u8_t *s, const unsigned char *buf, size_t len);
long   u8_next(u8_t *s, uint32_t *cp);
