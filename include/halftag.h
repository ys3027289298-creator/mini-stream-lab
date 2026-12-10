#include <stddef.h>
/* 半标签：流在标签中间被切断。 */
typedef struct { char buf[64]; size_t len; int in_tag; } ht_t;
size_t ht_feed(ht_t *s, const char *p, size_t n, char *out, size_t cap);
