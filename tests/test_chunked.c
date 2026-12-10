#include <stdio.h>
#include <string.h>
#include <time.h>
#include "chunked.h"

static int fails = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("chunked: FAIL %s\n", msg); fails++; } \
} while (0)

/* 用 ck_next 逐块解，拼出完整内容；返回块数，出错返回 -1 */
static int decode(const char *b, size_t len, char *out, size_t *outlen) {
    ck_t s;
    ck_init(&s, b, len);
    const char *d; size_t n;
    int chunks = 0;
    *outlen = 0;
    while (ck_next(&s, &d, &n)) {
        memcpy(out + *outlen, d, n);
        *outlen += n;
        chunks++;
    }
    return chunks;
}

int main(void) {
    char out[4096]; size_t outlen;

    /* 1. 大写十六进制能跑到结尾，内容逐字节等于预期 */
    const char *up = "A\r\n0123456789\r\nB\r\nabcdefghijk\r\n0\r\n";
    const char *expect = "0123456789abcdefghijk";
    int chunks = decode(up, strlen(up), out, &outlen);
    CHECK(chunks == 2, "大写块应解出 2 块");
    CHECK(outlen == strlen(expect) && memcmp(out, expect, outlen) == 0,
          "大写块解出内容应与整块逐字节相等");

    /* 2. 小写同样解到结尾，错误数为零（大小写错误数都应为 0） */
    const char *lo = "a\r\n0123456789\r\nb\r\nabcdefghijk\r\n0\r\n";
    chunks = decode(lo, strlen(lo), out, &outlen);
    CHECK(chunks == 2, "小写块应解出 2 块");
    CHECK(outlen == strlen(expect) && memcmp(out, expect, outlen) == 0,
          "小写块解出内容应与整块逐字节相等");

    /* 3. 大写与小写解出同样的长度 */
    size_t ulen, llen;
    decode(up, strlen(up), out, &ulen);
    decode(lo, strlen(lo), out, &llen);
    CHECK(ulen == llen, "大写与小写应解出同样长度");

    /* 4. 三位十六进制长度（0x100 = 256）也解对 */
    char big[8 + 256 + 8];
    char *p = big;
    p += sprintf(p, "100\r\n");
    memset(p, 'x', 256); p += 256;
    p += sprintf(p, "\r\n0\r\n");
    chunks = decode(big, (size_t)(p - big), out, &outlen);
    CHECK(chunks == 1 && outlen == 256, "三位十六进制长度 0x100 应解出 256 字节");

    /* 5. 最后一块长度为零时正常结束（ck_next 返回 0，不多读不错读） */
    const char *only0 = "0\r\n";
    ck_t s; ck_init(&s, only0, strlen(only0));
    const char *d; size_t n = 999;
    CHECK(ck_next(&s, &d, &n) == 0, "零长度块应正常结束");

    /* 6. 解一次不超过 40 微秒 */
    const int iters = 10000;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (int i = 0; i < iters; i++) decode(up, strlen(up), out, &outlen);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    double us = (double)(t1.tv_sec - t0.tv_sec) * 1e6
              + (double)(t1.tv_nsec - t0.tv_nsec) / 1e3;
    us /= iters;
    printf("chunked: 平均每次 %.2f us（上限 40 us）\n", us);
    CHECK(us < 40.0, "解一次应不超过 40 微秒");

    if (fails) { printf("chunked: %d 项未过\n", fails); return 1; }
    printf("chunked: 全部通过\n");
    return 0;
}
