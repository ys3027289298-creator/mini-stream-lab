#include <stddef.h>
/* 边界：判断某位置是否是记录的边界。 */
typedef struct { const char *buf; size_t len; } bd_t;
int bd_is_boundary(const bd_t *b, size_t pos);
