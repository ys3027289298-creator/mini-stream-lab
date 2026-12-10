#include <stddef.h>
/* 重同步：流错位后找下一个魔数。 */
typedef struct { const unsigned char *buf; size_t len; size_t pos; } rs2_t;
void rs2_init(rs2_t *s, const unsigned char *buf, size_t len);
long rs2_find_magic(rs2_t *s, unsigned char m0, unsigned char m1);
