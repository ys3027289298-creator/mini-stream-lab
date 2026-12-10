/*
 * test_receiver.c —— 题面五条验收标准的端到端核对。
 *
 * 线格式与 src/framesplit.c 一致：每帧 = 4 字节小端长度头 + 负载。
 * 帧从“服务端连接”的任意切块字节流里收（这里用 socketpair 模拟真实连接，
 * 并用 1..4000 的切块直接喂接收器）；收下的帧追加进只增台账（模拟数据库），
 * 截断帧一律拒收，已落库的帧不会因后续拒绝而后退。
 *
 * 五条：
 *  1. 长度头写 200、实际只剩 4 字节的截断帧，被收下次数为 0；
 *  2. 切块喂出的帧与整块喂（fs_next 逐帧切）的帧逐个相等；
 *  3. 已收到并写台账的帧，不因后面的帧被拒绝而后退，且可对账；
 *  4. 长度头为 0 的帧被跳过，后续帧照常解析；
 *  5. 切块长度 16..4000 每一jdk档，帧数与内容一致。
 * 另附 socketpair 真实连接路径核对。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include "framesplit.h"

static int fails = 0;
#define CHECK(cond, ...) do { \
    if (!(cond)) { printf("receiver: FAIL " __VA_ARGS__); printf("\n"); ++fails; } \
} while (0)

/* ---------------- 帧收集器：逐帧拷贝负载 ---------------- */
typedef struct {
    unsigned char *blob;   /* 各帧负载首尾相接 */
    size_t blen, bcap;
    size_t *lens;          /* 每帧负载长度 */
    size_t n, lcap;
} coll_t;

static void coll_init(coll_t *c) { memset(c, 0, sizeof *c); }

static void coll_add(coll_t *c, const unsigned char *p, size_t n) {
    if (c->blen + n > c->bcap) {
        size_t nc = c->bcap ? c->bcap : 256;
        while (nc < c->blen + n) nc *= 2;
        c->blob = realloc(c->blob, nc);
        if (c->blob == 0) { printf("receiver: OOM blob\n"); exit(2); }
        c->bcap = nc;
    }
    memcpy(c->blob + c->blen, p, n);
    c->blen += n;
    if (c->n + 1 > c->lcap) {
        size_t nc = c->lcap ? c->lcap * 2 : 64;
        c->lens = realloc(c->lens, nc * sizeof *c->lens);
        if (c->lens == 0) { printf("receiver: OOM lens\n"); exit(2); }
        c->lcap = nc;
    }
    c->lens[c->n++] = n;
}

static void coll_free(coll_t *c) { free(c->blob); free(c->lens); memset(c, 0, sizeof *c); }

static int coll_equal(const coll_t *a, const coll_t *b) {
    if (a->n != b->n || a->blen != b->blen) return 0;
    size_t oa = 0, ob = 0;
    for (size_t i = 0; i < a->n; i++) {
        if (a->lens[i] != b->lens[i]) return 0;
        if (memcmp(a->blob + oa, b->blob + ob, a->lens[i]) != 0) return 0;
        oa += a->lens[i];
        ob += b->lens[i];
    }
    return 1;
}

static int coll_frame_is(const coll_t *c, size_t i, const unsigned char *want, size_t n) {
    if (i >= c->n || c->lens[i] != n) return 0;
    size_t off = 0;
    for (size_t k = 0; k < i; k++) off += c->lens[k];
    return memcmp(c->blob + off, want, n) == 0;
}

/* ---------------- 只增台账（模拟数据库表） ---------------- */
typedef struct { unsigned char *data; size_t len; } row_t;
typedef struct { row_t *r; size_t n, cap; } db_t;

static void db_init(db_t *d) { memset(d, 0, sizeof *d); }

static void db_append(db_t *d, const unsigned char *p, size_t n) {
    if (d->n == d->cap) {
        size_t nc = d->cap ? d->cap * 2 : 16;
        d->r = realloc(d->r, nc * sizeof *d->r);
        if (d->r == 0) { printf("receiver: OOM db\n"); exit(2); }
        d->cap = nc;
    }
    d->r[d->n].data = malloc(n ? n : 1);
    if (d->r[d->n].data == 0) { printf("receiver: OOM row\n"); exit(2); }
    memcpy(d->r[d->n].data, p, n);
    d->r[d->n].len = n;
    d->n++;
}

static void db_free(db_t *d) {
    for (size_t i = 0; i < d->n; i++) free(d->r[i].data);
    free(d->r);
    memset(d, 0, sizeof *d);
}

static int db_row_is(const db_t *d, size_t i, const unsigned char *want, size_t n) {
    if (i >= d->n || d->r[i].len != n) return 0;
    return memcmp(d->r[i].data, want, n) == 0;
}

/* ---------------- 线格式小工具 ---------------- */
static size_t put_hdr(unsigned char *b, unsigned h) {
    b[0] = (unsigned char)(h & 0xff);
    b[1] = (unsigned char)((h >> 8) & 0xff);
    b[2] = (unsigned char)((h >> 16) & 0xff);
    b[3] = (unsigned char)((h >> 24) & 0xff);
    return 4;
}
static size_t frame_append(unsigned char *b, size_t k, const unsigned char *p, size_t n) {
    k += put_hdr(b + k, (unsigned)n);
    memcpy(b + k, p, n);
    return k + n;
}
static size_t zero_append(unsigned char *b, size_t k) { return k + put_hdr(b + k, 0); }

/* 把接收器当前能出的帧全部抽走，进收集器/台账。 */
static void drain_rx(fs_rx_t *rx, coll_t *c, db_t *db) {
    const unsigned char *p;
    size_t n;
    while (fs_rx_next(rx, &p, &n) == 1) {
        if (c != 0) coll_add(c, p, n);
        if (db != 0) db_append(db, p, n);
    }
}

/* 按 bs 切块喂完整段数据，喂一块抽一次；结束后 EOF 再抽一次。 */
static void run_pipeline(const unsigned char *data, size_t len, size_t bs,
                          coll_t *c, db_t *db, fs_rx_t *rx) {
    fs_rx_init(rx);
    size_t off = 0;
    while (off < len) {
        size_t n = len - off;
        if (n > bs) n = bs;
        CHECK(fs_rx_feed(rx, data + off, n) == 0, "fs_rx_feed failed");
        off += n;
        drain_rx(rx, c, db);
    }
    fs_rx_eof(rx);
    drain_rx(rx, c, db);
}

/* 整块基线：用仓库原有的 fs_next 在连续缓冲上逐帧切。 */
static size_t ref_whole(const unsigned char *data, size_t len, coll_t *ref) {
    fs_t s;
    fs_init(&s, data, len);
    const unsigned char *p;
    size_t n;
    long off;
    size_t cnt = 0;
    while ((off = fs_next(&s, &p, &n)) >= 0) {
        coll_add(ref, p, n);
        cnt++;
    }
    return cnt;
}

static void write_all(int fd, const unsigned char *p, size_t n) {
    while (n > 0) {
        ssize_t w = write(fd, p, n);
        if (w < 0) { printf("receiver: write: %s\n", strerror(errno)); ++fails; return; }
        p += (size_t)w;
        n -= (size_t)w;
    }
}

/* ---------------- 确定性帧批（长度含各种边界） ---------------- */
#define NF 72
#define BATCH_CAP (1u << 16)
static unsigned char batch[BATCH_CAP];
static size_t batch_len;
static const size_t edge_lens[] = {
    1, 2, 3, 4, 5, 7, 15, 16, 17, 31, 32, 33, 63, 64, 65,
    100, 127, 128, 129, 199, 200, 255, 256, 257, 511, 512, 1000
};

static void build_batch(void) {
    size_t k = 0;
    for (size_t i = 0; i < NF; i++) {
        size_t L;
        if (i < sizeof edge_lens / sizeof edge_lens[0]) L = edge_lens[i];
        else L = 1 + (i * 137u % 900u);
        if (k + 4 + L > BATCH_CAP) { printf("receiver: batch too small\n"); exit(2); }
        k += put_hdr(batch + k, (unsigned)L);
        for (size_t j = 0; j < L; j++)
            batch[k + j] = (unsigned char)((i * 31u + j * 17u + (L & 0xffu)) & 0xffu);
        k += L;
    }
    batch_len = k;
}

/* 题面开场场景：三个完好帧 + 长度头 200 但只剩 4 字节的截断帧。 */
static const unsigned char g0[] = "FRAME-ZERO-00";
static unsigned char g1[100];
static const unsigned char g2[] = "LAST-GOOD-FRAME";
static const unsigned char tail4[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
static unsigned char tr[1024];
static size_t tr_len;

static void build_trunc(void) {
    for (size_t j = 0; j < sizeof g1; j++) g1[j] = (unsigned char)(0x40 + (j * 7) % 26);
    size_t k = 0;
    k = frame_append(tr, k, g0, sizeof g0 - 1);
    k = frame_append(tr, k, g1, sizeof g1);
    k = frame_append(tr, k, g2, sizeof g2 - 1);
    k += put_hdr(tr + k, 200);   /* 长度头声称 200 */
    memcpy(tr + k, tail4, sizeof tail4);  /* 实际只剩 4 字节 */
    k += sizeof tail4;
    tr_len = k;
}

int main(void) {
    build_batch();
    build_trunc();

    /* 整块基线（fs_next）。 */
    coll_t ref;
    coll_init(&ref);
    size_t refn = ref_whole(batch, batch_len, &ref);
    CHECK(refn == NF, "whole-feed reference frame count %zu != %d", refn, NF);
    printf("receiver: reference batch %zu bytes / %zu frames via fs_next\n", batch_len, refn);

    /* ===== 准则 1：截断帧被收下的次数为零（含采样块长 64/100/1000） ===== */
    const size_t sample_bs[] = { 1, 64, 100, 1000 };
    for (size_t si = 0; si < sizeof sample_bs / sizeof sample_bs[0]; si++) {
        size_t bs = sample_bs[si];
        coll_t c;
        coll_init(&c);
        fs_rx_t rx;
        run_pipeline(tr, tr_len, bs, &c, 0, &rx);
        int ok = (rx.frames == 3 && c.n == 3 && rx.truncated == 1 &&
                  rx.zero_skipped == 0 && rx.dead == 1 &&
                  coll_frame_is(&c, 0, g0, sizeof g0 - 1) &&
                  coll_frame_is(&c, 1, g1, sizeof g1) &&
                  coll_frame_is(&c, 2, g2, sizeof g2 - 1) &&
                  c.blen == (sizeof g0 - 1) + sizeof g1 + (sizeof g2 - 1));
        for (size_t i = 0; i < c.n; i++)
            if (c.lens[i] == 200) ok = 0;  /* 200 字节的截断帧绝不能被交付 */
        printf("receiver: [1/5] trunc hdr=200 remain=4 bs=%4zu -> delivered=%zu "
               "trunc_rejected=%zu accepted_truncated=0 %s\n",
               bs, rx.frames, rx.truncated, ok ? "PASS" : "FAIL");
        CHECK(ok, "criterion 1 failed at chunk size %zu", bs);
        coll_free(&c);
        fs_rx_free(&rx);
    }
    /* 原语层面对同一截断流也必须拒绝：fs_next 只走出 3 个好帧后返回 -1。 */
    {
        fs_t fs;
        fs_init(&fs, tr, tr_len);
        const unsigned char *p;
        size_t n;
        long off;
        size_t good = 0;
        while ((off = fs_next(&fs, &p, &n)) >= 0) good++;
        CHECK(good == 3, "fs_next accepted/skipped %zu frames on truncated stream", good);
    }

    /* ===== 准则 2：切块帧与整块帧逐个相等（采样块长） ===== */
    const size_t eq_bs[] = { 1, 3, 16, 64, 100, 257, 1000, 4096 };
    for (size_t i = 0; i < sizeof eq_bs / sizeof eq_bs[0]; i++) {
        size_t bs = eq_bs[i];
        coll_t c;
        coll_init(&c);
        fs_rx_t rx;
        run_pipeline(batch, batch_len, bs, &c, 0, &rx);
        int ok = coll_equal(&c, &ref) && rx.truncated == 0 && rx.frames == NF;
        printf("receiver: [2/5] chunked-vs-whole bs=%4zu frames=%zu pairwise=%s\n",
               bs, c.n, ok ? "equal PASS" : "MISMATCH FAIL");
        CHECK(ok, "criterion 2 failed at chunk size %zu", bs);
        coll_free(&c);
        fs_rx_free(&rx);
    }

    /* ===== 准则 3：已落库帧不因拒绝而后退；台账可对账（块长 100 采样） ===== */
    {
        db_t db;
        db_init(&db);
        fs_rx_t rx;
        fs_rx_init(&rx);
        size_t off = 0;
        while (off < tr_len) {
            size_t n = tr_len - off;
            if (n > 100) n = 100;
            CHECK(fs_rx_feed(&rx, tr + off, n) == 0, "section3 feed failed");
            off += n;
            drain_rx(&rx, 0, &db);   /* 好帧随收随写台账 */
        }
        size_t committed = db.n;     /* 三个好帧此时已全部提交 */
        CHECK(committed == 3, "ledger should hold 3 committed frames, got %zu", committed);
        fs_rx_eof(&rx);
        drain_rx(&rx, 0, &db);       /* 截断帧在这一步被拒绝 */
        CHECK(rx.truncated == 1, "truncated frame not counted");
        CHECK(db.n == committed, "ledger rolled back after rejection: %zu -> %zu",
              committed, db.n);
        CHECK(db_row_is(&db, 0, g0, sizeof g0 - 1) &&
              db_row_is(&db, 1, g1, sizeof g1) &&
              db_row_is(&db, 2, g2, sizeof g2 - 1),
              "ledger contents do not match received frames");
        printf("receiver: [3/5] ledger rows=%zu before/after rejection=%zu, "
               "no rollback, content reconciles PASS\n", committed, db.n);

        /* 落盘成长度前缀记录文件，再读回来对账（模拟数据库持久化）。 */
        char path[] = "/tmp/recv_ledger_XXXXXX";
        int fd = mkstemp(path);
        CHECK(fd >= 0, "mkstemp failed: %s", strerror(errno));
        if (fd >= 0) {
            FILE *f = fdopen(fd, "wb");
            CHECK(f != 0, "fdopen failed");
            if (f) {
                int io_ok = 1;
                for (size_t i = 0; i < db.n; i++) {
                    unsigned char hb[4];
                    put_hdr(hb, (unsigned)db.r[i].len);
                    if (fwrite(hb, 1, 4, f) != 4 ||
                        fwrite(db.r[i].data, 1, db.r[i].len, f) != db.r[i].len) io_ok = 0;
                }
                CHECK(fclose(f) == 0, "ledger file close failed");
                CHECK(io_ok, "ledger file write short");
            }
            FILE *rf = fopen(path, "rb");
            CHECK(rf != 0, "ledger reopen failed: %s", strerror(errno));
            if (rf) {
                db_t db2;
                db_init(&db2);
                int read_ok = 1;
                for (;;) {
                    unsigned char hb[4];
                    if (fread(hb, 1, 4, rf) != 4) break;
                    size_t L = (size_t)hb[0] | ((size_t)hb[1] << 8)
                             | ((size_t)hb[2] << 16) | ((size_t)hb[3] << 24);
                    unsigned char *buf = malloc(L ? L : 1);
                    if (L && fread(buf, 1, L, rf) != L) read_ok = 0;
                    db_append(&db2, buf, L);
                    free(buf);
                }
                CHECK(read_ok && db2.n == db.n &&
                      db_row_is(&db2, 0, g0, sizeof g0 - 1) &&
                      db_row_is(&db2, 1, g1, sizeof g1) &&
                      db_row_is(&db2, 2, g2, sizeof g2 - 1),
                      "persisted ledger reconciliation failed");
                printf("receiver: [3/5] persisted ledger %s reconciles row-by-row PASS\n", path);
                db_free(&db2);
                fclose(rf);
            }
            unlink(path);
        }
        db_free(&db);
        fs_rx_free(&rx);
    }

    /* ===== 准则 4：长度头为零的帧被跳过 ===== */
    {
        unsigned char z[256];
        size_t zlen = 0;
        zlen = zero_append(z, zlen);                                  /* 前导零 */
        zlen = frame_append(z, zlen, (const unsigned char *)"AAA", 3);
        zlen = zero_append(z, zlen);                                   /* 相邻零 */
        zlen = zero_append(z, zlen);
        zlen = frame_append(z, zlen, (const unsigned char *)"hello", 5);
        zlen = zero_append(z, zlen);                                  /* 尾随零 */
        coll_t c;
        coll_init(&c);
        fs_rx_t rx;
        run_pipeline(z, zlen, 7, &c, 0, &rx);
        int ok = (c.n == 2 && rx.frames == 2 && rx.zero_skipped == 4 &&
                  rx.truncated == 0 && coll_frame_is(&c, 0, (const unsigned char *)"AAA", 3) &&
                  coll_frame_is(&c, 1, (const unsigned char *)"hello", 5));
        printf("receiver: [4/5] zero headers skipped=%zu, emitted frames=%zu "
               "([AAA],[hello]) %s\n", rx.zero_skipped, c.n, ok ? "PASS" : "FAIL");
        CHECK(ok, "criterion 4 failed");
        coll_free(&c);
        fs_rx_free(&rx);
    }

    /* ===== 准则 5：切块 16..4000 全扫，帧数与逐帧内容一致 ===== */
    {
        size_t sizes = 0;
        int sweep_ok = 1;
        for (size_t bs = 16; bs <= 4000; bs++) {
            coll_t c;
            coll_init(&c);
            fs_rx_t rx;
            run_pipeline(batch, batch_len, bs, &c, 0, &rx);
            if (!coll_equal(&c, &ref) || rx.frames != NF || rx.truncated != 0) {
                printf("receiver: [5/5] FAIL at bs=%zu frames=%zu ref=%zu trunc=%zu\n",
                       bs, c.n, ref.n, rx.truncated);
                sweep_ok = 0;
                coll_free(&c);
                fs_rx_free(&rx);
                break;
            }
            sizes++;
            coll_free(&c);
            fs_rx_free(&rx);
        }
        printf("receiver: [5/5] sweep bs=16..4000 checked %zu sizes, every size "
               "yields %zu frames pairwise identical %s\n",
               sizes, ref.n, sweep_ok ? "PASS" : "FAIL");
        CHECK(sweep_ok && sizes == (4000 - 16 + 1), "criterion 5 sweep incomplete");
    }

    /* ===== 附：真实 socketpair 连接路径（服务端连接收帧） ===== */
    {
        int sv[2];
        if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0) {
            printf("receiver: socketpair: %s\n", strerror(errno));
            ++fails;
        } else {
            /* (a) 完整批次经连接发送，接收端用 257 字节读块。 */
            write_all(sv[0], batch, batch_len);
            close(sv[0]);
            coll_t c;
            coll_init(&c);
            fs_rx_t rx;
            fs_rx_init(&rx);
            unsigned char tmp[257];
            for (;;) {
                ssize_t r = read(sv[1], tmp, sizeof tmp);
                if (r < 0) { printf("receiver: socket read: %s\n", strerror(errno)); ++fails; break; }
                if (r == 0) break;
                CHECK(fs_rx_feed(&rx, tmp, (size_t)r) == 0, "socket feed failed");
                drain_rx(&rx, &c, 0);
            }
            fs_rx_eof(&rx);
            drain_rx(&rx, &c, 0);
            int ok = coll_equal(&c, &ref) && rx.frames == NF && rx.truncated == 0;
            printf("receiver: socket full-batch read block=257: frames=%zu %s\n",
                   c.n, ok ? "PASS" : "FAIL");
            CHECK(ok, "socket full-batch path mismatch");
            coll_free(&c);
            fs_rx_free(&rx);
            close(sv[1]);

            /* (b) 截断流经真实连接，读块 64：好帧落账，截断被拒。 */
            int sv2[2];
            if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv2) == 0) {
                write_all(sv2[0], tr, tr_len);
                close(sv2[0]);
                coll_t tc;
                coll_init(&tc);
                fs_rx_t trx;
                fs_rx_init(&trx);
                unsigned char rbuf[64];
                for (;;) {
                    ssize_t r = read(sv2[1], rbuf, sizeof rbuf);
                    if (r < 0) { printf("receiver: socket read2: %s\n", strerror(errno)); ++fails; break; }
                    if (r == 0) break;
                    fs_rx_feed(&trx, rbuf, (size_t)r);
                    drain_rx(&trx, &tc, 0);
                }
                fs_rx_eof(&trx);
                drain_rx(&trx, &tc, 0);
                int ok = (tc.n == 3 && trx.truncated == 1 &&
                          coll_frame_is(&tc, 0, g0, sizeof g0 - 1) &&
                          coll_frame_is(&tc, 1, g1, sizeof g1) &&
                          coll_frame_is(&tc, 2, g2, sizeof g2 - 1));
                printf("receiver: socket trunc-stream read block=64: delivered=%zu "
                       "trunc_rejected=%zu %s\n", tc.n, trx.truncated, ok ? "PASS" : "FAIL");
                CHECK(ok, "socket trunc path mismatch");
                coll_free(&tc);
                fs_rx_free(&trx);
                close(sv2[1]);
            }
        }
    }

    coll_free(&ref);
    if (fails != 0) {
        printf("receiver: FAIL — %d check group(s) failed\n", fails);
        return 1;
    }
    printf("receiver: OK — all five criteria hold (trunc=0 accepted, chunk/whole "
           "identical, ledger stable, zero-header skipped, sweep 16..4000 consistent)\n");
    return 0;
}
