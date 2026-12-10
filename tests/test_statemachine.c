#include <stdio.h>
#include "statemachine.h"
int main(void) {
    sm_t s;
    sm_init(&s);
    unsigned char seq[] = {0x01, 'a', 0x02, 'b', 0x02};
    for (size_t i = 0; i < sizeof seq; i++) {
        int st = sm_feed(&s, seq[i]);
        printf("statemachine: byte %02x -> state %d count %u\n", seq[i], st, s.count);
    }
    printf("statemachine: final state %d (expect 3 END)\n", (int)s.st);
    if (s.st != SM_END) { printf("statemachine: FAIL 没到 END\n"); return 1; }
    return 0;
}
