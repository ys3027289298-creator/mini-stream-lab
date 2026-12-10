#include <stddef.h>
/* 分块传输：每块前面是十六进制的长度。 */
typedef struct { const char *buf; size_t len; size_t pos; } ck_t;
void ck_init(ck_t *s, const char *buf, size_t len);
int  ck_next(ck_t *s, const char **data, size_t *datalen);
