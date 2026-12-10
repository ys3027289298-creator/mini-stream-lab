#include <stdio.h>
#include "varhdr.h"
int main(void) {
    unsigned char v[] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x01};
    vh_t o;
    int ok = vh_parse(v, sizeof v, &o);
    printf("varhdr: ok=%d value=%lu used=%zu\n", ok, o.value, o.used);
    return 0;
}
