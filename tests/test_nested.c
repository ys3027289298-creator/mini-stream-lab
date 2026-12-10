#include <stdio.h>
#include <string.h>
#include "nested.h"
int main(void) {
    const char *a = "(]";
    const char *b = "(((";
    int m = 0;
    printf("nested: (] depth=%d max=%d (expect fail)\n", nested_depth(a, strlen(a), &m), m);
    printf("nested: ((( depth=%d max=%d\n", nested_depth(b, strlen(b), &m), m);
    return 0;
}
