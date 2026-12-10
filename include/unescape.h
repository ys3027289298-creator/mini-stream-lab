#include <stddef.h>
/* 转义：反斜杠加字符。 */
size_t unescape(const char *in, size_t n, char *out, size_t cap);
