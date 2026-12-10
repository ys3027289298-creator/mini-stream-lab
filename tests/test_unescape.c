#include <stdio.h>
#include <string.h>
#include "unescape.h"
int main(void) {
    const char *in = "a\\nb\\";
    char out[64];
    size_t n = unescape(in, strlen(in), out, sizeof out);
    printf("unescape: n=%zu out=[%.*s]\n", n, (int)n, out);
    if (n != 3 || out[0] != 'a' || out[1] != '\n' || out[2] != 'b') {
        printf("unescape: FAIL 末尾孤立反斜杠处理错\n"); return 1; }
    return 0;
}
