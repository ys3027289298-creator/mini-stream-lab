#include <stdio.h>
#include "reset.h"
int main(void) {
    rs_t s;
    rs_init(&s);
    s.in_escape = 1;
    s.count = 7;
    rs_reset(&s);
    printf("reset: in_escape=%d count=%u (expect 0 0)\n", s.in_escape, s.count);
    if (s.in_escape != 0) { printf("reset: FAIL 转义标记没清\n"); return 1; }
    return 0;
}
