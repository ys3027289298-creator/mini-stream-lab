#include <stddef.h>
/* 跨块：一个记录被切在两个块里。 */
typedef struct { char a[32]; size_t alen; char b[32]; size_t blen; } cb_t;
size_t cb_join(const cb_t *s, char *out, size_t cap);
