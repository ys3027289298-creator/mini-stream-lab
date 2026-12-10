#include <stddef.h>
/* 帧切分：四字节长度头加负载。 */
typedef struct { const unsigned char *buf; size_t len; size_t pos; } fs_t;
void fs_init(fs_t *s, const unsigned char *buf, size_t len);
long fs_next(fs_t *s, const unsigned char **pay, size_t *paylen);
