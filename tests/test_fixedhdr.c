#include <stdio.h>
#include "fixedhdr.h"
int main(void) {
    unsigned char shortp[3] = {1, 0, 2};
    fh_t h;
    printf("fixedhdr: parse 3 bytes -> %d\n", fh_parse(shortp, 3, &h));
    printf("fixedhdr: type=%d len=%d\n", h.type, h.len);
    return 0;
}
