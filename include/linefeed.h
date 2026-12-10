#include <stddef.h>
/* 行切分：从缓冲里找下一个换行。 */
typedef struct { const char *buf; size_t len; size_t pos; } lf_t;
void lf_init(lf_t *s, const char *buf, size_t len);
long lf_next(lf_t *s, const char **line, size_t *linelen);
