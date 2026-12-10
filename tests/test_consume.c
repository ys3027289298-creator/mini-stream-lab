#include <stdio.h>
#include "consume.h"
int main(void) {
    cs_t s;
    cs_init(&s, 10);
    size_t got = cs_consume(&s, 4);
    printf("consume 4: got=%zu pos=%zu\n", got, s.pos);
    got = cs_consume(&s, 20);
    printf("consume 20 when 6 left: got=%zu pos=%zu (expect got=6)\n", got, s.pos);
    if (got != 6 || s.pos > 10) { printf("consume: FAIL 越界消费\n"); return 1; }
    return 0;
}
