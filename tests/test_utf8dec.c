#include <stdio.h>
#include <string.h>
#include "utf8dec.h"
int main(void) {
    const unsigned char s[] = {0x41, 0xE4, 0xB8, 0xAD, 0};
    u8_t d;
    u8_init(&d, s, 4);
    uint32_t cp;
    while (u8_next(&d, &cp) >= 0) printf("utf8dec: U+%04X\n", cp);
    u8_init(&d, s, 4);
    u8_next(&d, &cp);
    u8_next(&d, &cp);
    printf("utf8dec: second cp U+%04X (expect U+4E2D)\n", cp);
    if (cp != 0x4E2D) { printf("utf8dec: FAIL 三字节序列解错\n"); return 1; }
    return 0;
}
