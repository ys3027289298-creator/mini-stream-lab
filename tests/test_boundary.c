#include <stdio.h>
#include <string.h>
#include "boundary.h"
int main(void) {
    bd_t b;
    b.buf = "a\nb";
    b.len = 3;
    printf("boundary at 0: %d (expect 1)\n", bd_is_boundary(&b, 0));
    printf("boundary at 2: %d (expect 1)\n", bd_is_boundary(&b, 2));
    return 0;
}
