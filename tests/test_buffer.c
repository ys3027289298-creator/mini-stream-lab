#include <stdio.h>
#include <string.h>
#include "buffer.h"
int main(void) {
    bf_t s;
    unsigned char big[100];
    unsigned char out[100];
    memset(big, 'z', sizeof big);
    bf_init(&s);
    size_t a = bf_append(&s, big, sizeof big);
    printf("buffer: appended %zu into cap 64 (expect 64)\n", a);
    size_t t = bf_take(&s, out, sizeof out);
    printf("buffer: taken %zu\n", t);
    return 0;
}
