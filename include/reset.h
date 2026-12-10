#include <stddef.h>
/* 复位：把解析器清回初始态。 */
typedef struct { int state; unsigned count; size_t pos; int in_escape; } rs_t;
void rs_init(rs_t *s);
void rs_reset(rs_t *s);
