#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "crossblock.h"

#define RECLEN 17
#define NREC 200
#define TOTAL (RECLEN * NREC)

typedef struct {
    unsigned char *buf;
    size_t len;
    size_t cap;
    size_t records;
} coll_t;

static void collect(void *ctx, const unsigned char *rec, size_t len) {
    coll_t *c = ctx;
    if (c->len + len > c->cap) {
        while (c->len + len > c->cap) c->cap = c->cap ? c->cap * 2 : 64;
        c->buf = realloc(c->buf, c->cap);
    }
    memcpy(c->buf + c->len, rec, len);
    c->len += len;
    c->records++;
}

/* 跑一遍并保留拼接结果，供逐字节比对。 */
static int run_keep(const unsigned char *ref, size_t reflen, size_t bs,
                    coll_t *c, size_t *tail_records) {
    memset(c, 0, sizeof *c);
    cb_asm_t asm_;
    cb_asm_init(&asm_, RECLEN);
    size_t off = 0;
    while (off < reflen) {
        size_t n = reflen - off;
        if (n > bs) n = bs;
        cb_feed(&asm_, ref + off, n, collect, c);
        off += n;
    }
    *tail_records = cb_flush(&asm_, collect, c);
    return 0;
}

int main(void) {
    int fail = 0;

    /* 0. 原双片段用例：cb_join 必须把两块都拼出来。 */
    cb_t s;
    memset(&s, 0, sizeof s);
    memcpy(s.a, "hello ", 6); s.alen = 6;
    memcpy(s.b, "world", 5); s.blen = 5;
    char out[64];
    size_t n = cb_join(&s, out, sizeof out);
    out[n] = 0;
    printf("crossblock: [%s] len=%zu (expect 11)\n", out, n);
    if (n != 11 || memcmp(out, "hello world", 11) != 0) {
        printf("crossblock: FAIL 第二块丢了\n"); fail = 1;
    }

    /* 构造定长记录流：每条 17 字节，字节确定性分布，错位即可被发现。 */
    unsigned char ref[TOTAL];
    for (size_t i = 0; i < TOTAL; i++) ref[i] = (unsigned char)(i * 31 + 7);

    /* 1. 采样块长：8（原缺陷下丢 4 字节）、16、64，修复后丢字节数为零，
          且拼接结果与整块读逐字节相等。 */
    const size_t samples[] = {8, 16, 64};
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; i++) {
        coll_t c; size_t tail;
        run_keep(ref, TOTAL, samples[i], &c, &tail);
        size_t lost = TOTAL - c.len;
        printf("block=%3zu: out=%zu lost=%zu records=%zu tail=%zu\n",
               samples[i], c.len, lost, c.records, tail);
        if (lost != 0 || c.len != TOTAL ||
            memcmp(c.buf, ref, TOTAL) != 0 || tail != 0) {
            printf("crossblock: FAIL 块长 %zu 拼接与整块读不一致\n", samples[i]);
            fail = 1;
        }
        free(c.buf);
    }

    /* 2. 一条记录跨三个块：块长 8 时，首条记录 [0..16] 落在
          [0..7]、[8..15]、[16..23] 三个块里。 */
    {
        cb_asm_t asm_;
        cb_asm_init(&asm_, RECLEN);
        coll_t c; memset(&c, 0, sizeof c);
        cb_feed(&asm_, ref + 0, 8, collect, &c);
        cb_feed(&asm_, ref + 8, 8, collect, &c);
        if (c.records != 0) { printf("crossblock: FAIL 三块未凑齐就吐记录\n"); fail = 1; }
        cb_feed(&asm_, ref + 16, 8, collect, &c);
        if (c.records != 1 || c.len != RECLEN ||
            memcmp(c.buf, ref, RECLEN) != 0) {
            printf("crossblock: FAIL 跨三块的记录不完整\n"); fail = 1;
        }
        size_t tail = cb_flush(&asm_, collect, &c);
        /* 第三次喂入用掉 1 字节凑齐记录，剩余 7 字节作零头。 */
        if (tail != 1 || c.records != 2 ||
            memcmp(c.buf + RECLEN, ref + RECLEN, 7) != 0) {
            printf("crossblock: FAIL 三块用例的零头处理错误\n"); fail = 1;
        }
        printf("three-block span: record0 17 bytes intact, tail 7 bytes flushed\n");
        free(c.buf);
    }

    /* 3. 块边界落在记录边界上（块长=17）：每块恰好一条记录，
          不重复、不丢失；块长=34 时每块两条。 */
    for (size_t bs = RECLEN; bs <= 2 * RECLEN; bs += RECLEN) {
        coll_t c; size_t tail;
        run_keep(ref, TOTAL, bs, &c, &tail);
        if (c.records != NREC || tail != 0 ||
            c.len != TOTAL || memcmp(c.buf, ref, TOTAL) != 0) {
            printf("crossblock: FAIL 对齐块长 %zu 出现重复/丢失\n", bs); fail = 1;
        }
        free(c.buf);
    }
    {
        /* 块长 17：每次 feed 应恰好吐出一条记录，零头始终为零。 */
        cb_asm_t asm_;
        cb_asm_init(&asm_, RECLEN);
        coll_t c; memset(&c, 0, sizeof c);
        for (size_t off = 0; off < TOTAL; off += RECLEN) {
            size_t before = c.records;
            cb_feed(&asm_, ref + off, RECLEN, collect, &c);
            if (c.records != before + 1) {
                printf("crossblock: FAIL 对齐边界处记录数异常\n"); fail = 1;
            }
        }
        if (cb_flush(&asm_, collect, &c) != 0) {
            printf("crossblock: FAIL 对齐流结束时多出零头\n"); fail = 1;
        }
        free(c.buf);
    }

    /* 4. 块长从 17 到 4000 全扫：拼出的记录数一致，且与整块读逐字节相等。 */
    for (size_t bs = 17; bs <= 4000; bs++) {
        coll_t c; size_t tail;
        run_keep(ref, TOTAL, bs, &c, &tail);
        if (c.records != NREC || c.len != TOTAL || tail != 0 ||
            memcmp(c.buf, ref, TOTAL) != 0) {
            printf("crossblock: FAIL 块长 %zu 下记录数=%zu 字节=%zu tail=%zu\n",
                   bs, c.records, c.len, tail);
            fail = 1;
            free(c.buf);
            break;
        }
        free(c.buf);
    }
    printf("sweep bs=17..4000: %d records each, byte-identical, zero loss\n",
           NREC);

    /* 5. 归档流被截断时，flush 只交一次残余零头，再 flush 为空。 */
    {
        cb_asm_t asm_;
        cb_asm_init(&asm_, RECLEN);
        coll_t c; memset(&c, 0, sizeof c);
        size_t cut = TOTAL - 5;   /* 最后一条记录只到 12 字节 */
        for (size_t off = 0; off < cut;) {
            size_t n = cut - off;
            if (n > 100) n = 100;
            cb_feed(&asm_, ref + off, n, collect, &c);
            off += n;
        }
        size_t tail = cb_flush(&asm_, collect, &c);
        if (tail != 1 || c.records != NREC ||
            c.len != TOTAL - 5 ||
            memcmp(c.buf, ref, TOTAL - 5) != 0) {
            printf("crossblock: FAIL 截断流的零头归档错误\n"); fail = 1;
        }
        if (cb_flush(&asm_, collect, &c) != 0) {
            printf("crossblock: FAIL 零头被重复交出\n"); fail = 1;
        }
        printf("truncated stream: %d full records + one 12-byte tail, no dup\n",
               NREC - 1);
        free(c.buf);
    }

    if (fail) return 1;
    printf("crossblock: OK\n");
    return 0;
}
