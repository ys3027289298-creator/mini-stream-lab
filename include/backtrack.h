#include <stddef.h>
/* 回溯：匹配失败时退回到上一个位置。 */
typedef struct { const char *buf; size_t len; size_t pos; size_t mark; } bt_t;
void   bt_init(bt_t *s, const char *buf, size_t len);
void   bt_mark(bt_t *s);
int    bt_back(bt_t *s);
