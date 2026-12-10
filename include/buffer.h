#include <stddef.h>
/* 环形缓冲：追加与取出。 */
#define BF 64
typedef struct { unsigned char b[BF]; size_t head; size_t tail; } bf_t;
void   bf_init(bf_t *s);
size_t bf_append(bf_t *s, const void *p, size_t n);
size_t bf_take(bf_t *s, void *out, size_t n);
