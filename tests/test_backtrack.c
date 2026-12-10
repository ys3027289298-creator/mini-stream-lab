#include <stdio.h>
#include <string.h>
#include "backtrack.h"
int main(void) {
    bt_t s;
    bt_init(&s, "abcdef", 6);
    s.pos = 4;
    bt_mark(&s);
    s.pos = 5;
    bt_back(&s);
    printf("backtrack: after back pos=%zu (expect 4)\n", s.pos);
    if (s.pos != 4) { printf("backtrack: FAIL 没回到标记点\n"); return 1; }
    return 0;
}
