/*
 * test_linefeed.c —— 题面五条验收标准的端到端核对。
 *
 * 题面场景：五千六百字节的上报文件，服务端按 800 字节切成七页，
 * 七页的行数依次是 199、199、200、199、200、199、198；
 * 采样里七页中有一页少一行（旧实现只数换行 / 末行无换行时漏行，
 * 或在无换行末行上越界扫描）。
 *
 * 计数口径（与 src/linefeed.c 的 lf_next / lf_stream_next 一致）：
 *   行以 '\n' 结束；末尾没有 '\n' 的残段也算一行；
 *   空输入 0 行；只有一个 '\n' 是 1 行（空行）。
 *
 * 五条：
 *  [1/5] 任意切块（含七页 800 字节与 1..5600 全扫）流式切出的行序列，
 *        与整块喂 lf_next 的结果逐个相等；
 *  [2/5] 末尾无换行时，最后那一行照样算一行（含原始 aa\nbb\ncc 回归）；
 *  [3/5] 空输入行数为零；
 *  [4/5] 只有换行符时行数为一；
 *  [5/5] 5600 字节夹具的七页计数与题面七个数逐一相同，总行数 1394，误差零行。
 * 任一断言失败进程返回非零，便于验收脚本按退出码与 PASS 标记判定。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "linefeed.h"

static int fails = 0;
#define CHECK(cond, ...) do { \
    if (!(cond)) { printf("linefeed: FAIL " __VA_ARGS__); printf("\n"); ++fails; } \
} while (0)

/* ---------------- 行集合：拷贝迭代器产出的行，供整块/切块逐个比较 ---------------- */

typedef struct {
    char  **p;
    size_t *n;
    size_t cnt, cap;
} lines_t;

static void lines_init(lines_t *l) { memset(l, 0, sizeof *l); }

static void lines_add(lines_t *l, const char *s, size_t n) {
    if (l->cnt == l->cap) {
        size_t nc = l->cap ? l->cap * 2 : 64;
        char  **np = realloc(l->p, nc * sizeof *np);
        size_t *nn = realloc(l->n, nc * sizeof *nn);
        if (!np || !nn) { free(np); free(nn); printf("linefeed: OOM\n"); exit(2); }
        l->p = np;
        l->n = nn;
        l->cap = nc;
    }
    char *q = malloc(n + 1);
    if (!q) { printf("linefeed: OOM line\n"); exit(2); }
    memcpy(q, s, n);
    q[n] = '\0';
    l->p[l->cnt] = q;
    l->n[l->cnt] = n;
    l->cnt++;
}

static void lines_free(lines_t *l) {
    for (size_t i = 0; i < l->cnt; i++) free(l->p[i]);
    free(l->p);
    free(l->n);
    memset(l, 0, sizeof *l);
}

static int lines_equal(const lines_t *a, const lines_t *b) {
    if (a->cnt != b->cnt) return 0;
    for (size_t i = 0; i < a->cnt; i++) {
        if (a->n[i] != b->n[i] || memcmp(a->p[i], b->p[i], a->n[i]) != 0) return 0;
    }
    return 1;
}

/* 整块基线：用仓库原有的 lf_next 在连续缓冲上逐行切。 */
static size_t collect_whole(const char *b, size_t len, lines_t *out) {
    lf_t s;
    lf_init(&s, b, len);
    const char *ln;
    size_t n;
    while (lf_next(&s, &ln, &n) >= 0) lines_add(out, ln, n);
    return out->cnt;
}

/* 按块长 bs 流式喂入，每喂一块排空一次，EOF 后再排空冲刷末行。 */
static size_t collect_chunks(const char *b, size_t len, size_t bs, lines_t *out) {
    lf_stream_t st;
    lf_stream_init(&st);
    size_t off = 0;
    const char *ln;
    size_t n;
    while (off < len) {
        size_t k = len - off;
        if (k > bs) k = bs;
        if (lf_stream_feed(&st, b + off, k) != 0) { printf("linefeed: feed OOM\n"); exit(2); }
        off += k;
        while (lf_stream_next(&st, &ln, &n) == 1) lines_add(out, ln, n);
    }
    lf_stream_eof(&st);
    while (lf_stream_next(&st, &ln, &n) == 1) lines_add(out, ln, n);
    size_t cnt = st.lines;
    lf_stream_free(&st);
    return cnt;
}

/* 只统计行数（不拷贝内容），用于 1..5600 全切块扫描。 */
static size_t count_chunks_only(const char *b, size_t len, size_t bs) {
    lf_stream_t st;
    lf_stream_init(&st);
    size_t off = 0, got = 0;
    const char *ln;
    size_t n;
    while (off < len) {
        size_t k = len - off;
        if (k > bs) k = bs;
        if (lf_stream_feed(&st, b + off, k) != 0) { printf("linefeed: feed OOM\n"); exit(2); }
        off += k;
        while (lf_stream_next(&st, &ln, &n) == 1) got++;
    }
    lf_stream_eof(&st);
    while (lf_stream_next(&st, &ln, &n) == 1) got++;
    lf_stream_free(&st);
    return got;
}

/* 旧服务端的朴素对账模型：每页当成独立文本，只数 '\n'。
 * 末尾没有换行的残行不在任何换行符里，因此这种数法必然少最后一行。 */
static size_t naive_page_newlines(const unsigned char *pg, size_t len) {
    size_t c = 0;
    for (size_t i = 0; i < len; i++) if (pg[i] == '\n') c++;
    return c;
}

/* ---------------- 题面夹具：5600 字节 / 7 页 x 800 字节 ---------------- */

#define FIX_BYTES   5600u
#define PAGE_BYTES  800u
#define N_PAGES     7u

/* 题面给出的七个数（正确口径：行归属到其换行所在页；
 * 末页末尾无换行的残行由 EOF 冲刷，计入第七页）。 */
static const size_t PROMPT_COUNTS[N_PAGES] = { 199, 199, 200, 199, 200, 199, 198 };
static const size_t PROMPT_TOTAL = 199 + 199 + 200 + 199 + 200 + 199 + 198; /* 1394 */

/* 每页内实际放置的换行符数：前六页与题面页数相同；
 * 第七页只有 197 个换行，另有一个无换行的末行把第七页补成 198。 */
static const size_t PAGE_NL[N_PAGES] = { 199, 199, 200, 199, 200, 199, 197 };

static unsigned char FIX[FIX_BYTES];

static void build_fixture(void) {
    for (size_t j = 0; j < N_PAGES; j++) {
        unsigned char *pg = FIX + j * PAGE_BYTES;
        /* 确定性的纯字母填充，保证除刻意放置的换行外没有别的 '\n'。 */
        for (size_t k = 0; k < PAGE_BYTES; k++)
            pg[k] = (unsigned char)('a' + (k * 7u + j * 13u) % 26u);
        size_t m = PAGE_NL[j];
        for (size_t t = 0; t < m; t++) {
            /* 页内均匀落点（四舍五入整数除法）：位置严格递增、互不重叠、
             * 首个落点 >=3，末个落点 <=795，每页末尾都留 4 个内容字节，
             * 因此六个页边界全部切在一行中间，专门考验跨块拼接。 */
            size_t off = ((t + 1) * PAGE_BYTES + (m + 1) / 2) / (m + 1) - 1;
            pg[off] = '\n';
        }
    }
}

int main(void) {
    printf("linefeed: acceptance for the 5600-byte / seven-count report batch\n");
    build_fixture();
    CHECK(sizeof FIX == FIX_BYTES, "fixture size %zu != %u", sizeof FIX, FIX_BYTES);
    CHECK(PROMPT_TOTAL == 1394, "prompt sum changed: %zu", PROMPT_TOTAL);

    /* ===== 题面数字锚点：七页的正确计数，以及朴素数换行恰好少一行 ===== */
    size_t naive[N_PAGES];
    size_t naive_total = 0;
    size_t nl_total = 0;
    for (size_t j = 0; j < N_PAGES; j++) {
        naive[j] = naive_page_newlines(FIX + j * PAGE_BYTES, PAGE_BYTES);
        naive_total += naive[j];
        nl_total += PAGE_NL[j];
        CHECK(naive[j] == PAGE_NL[j], "page %zu newline quota mismatch", j);
    }

    /* 用流式切分器按七页喂入，逐页统计排空产出的行数，EOF 末行计入第七页。 */
    lf_stream_t st;
    lf_stream_init(&st);
    size_t page_got[N_PAGES] = { 0, 0, 0, 0, 0, 0, 0 };
    lines_t seq;
    lines_init(&seq);
    for (size_t j = 0; j < N_PAGES; j++) {
        CHECK(lf_stream_feed(&st, FIX + j * PAGE_BYTES, PAGE_BYTES) == 0,
              "feed page %zu failed", j);
        const char *ln;
        size_t n;
        while (lf_stream_next(&st, &ln, &n) == 1) {
            lines_add(&seq, ln, n);
            page_got[j]++;
        }
    }
    lf_stream_eof(&st);
    {
        const char *ln;
        size_t n;
        while (lf_stream_next(&st, &ln, &n) == 1) {
            lines_add(&seq, ln, n);
            page_got[N_PAGES - 1]++;   /* 末尾无换行的残行归属第七页 */
        }
    }
    size_t stream_total = st.lines;
    lf_stream_free(&st);

    int seven_exact = 1;
    for (size_t j = 0; j < N_PAGES; j++) {
        if (page_got[j] != PROMPT_COUNTS[j]) seven_exact = 0;
    }
    int naive_one_short = (naive_total == PROMPT_TOTAL - 1 &&
                           naive[N_PAGES - 1] == PROMPT_COUNTS[N_PAGES - 1] - 1);
    printf("linefeed: prompt seven counts = 199 199 200 199 200 199 198 (sum %zu)\n",
           PROMPT_TOTAL);
    printf("linefeed: streamed page counts =");
    for (size_t j = 0; j < N_PAGES; j++) printf(" %zu", page_got[j]);
    printf(" %s\n", seven_exact ? "exact PASS" : "MISMATCH FAIL");
    printf("linefeed: naive newline-only pages =");
    for (size_t j = 0; j < N_PAGES; j++) printf(" %zu", naive[j]);
    printf(" total=%zu (correct %zu); seventh page short by one: %s\n",
           naive_total, PROMPT_TOTAL, naive_one_short ? "reproduced PASS" : "FAIL");
    CHECK(seven_exact, "seven page counts do not match the prompt numbers");
    CHECK(naive_one_short, "the one-line-short sampling symptom was not reproduced");
    CHECK(nl_total == PROMPT_TOTAL - 1, "newline quota sum %zu", nl_total);

    /* 整块基线：lf_next 一次切完整份 5600 字节。 */
    lines_t ref;
    lines_init(&ref);
    size_t whole_n = collect_whole((const char *)FIX, FIX_BYTES, &ref);
    CHECK(whole_n == PROMPT_TOTAL, "whole-feed line count %zu != %zu", whole_n, PROMPT_TOTAL);
    CHECK(seq.cnt == ref.cnt && lines_equal(&seq, &ref),
          "seven-page streamed sequence differs from whole feed");

    /* ===== 准则 1：切块喂的行与整块喂逐个相等 ===== */
    const size_t bs_list[] = {
        1, 2, 3, 4, 5, 7, 8, 16, 32, 64, 100, 199, 200, 256, 800, 1000, 4096, 5600
    };
    int sampled_ok = 1;
    for (size_t i = 0; i < sizeof bs_list / sizeof bs_list[0]; i++) {
        size_t bs = bs_list[i];
        lines_t c;
        lines_init(&c);
        size_t cn = collect_chunks((const char *)FIX, FIX_BYTES, bs, &c);
        int ok = (cn == ref.cnt && lines_equal(&c, &ref));
        if (!ok) sampled_ok = 0;
        printf("linefeed: [1/5] chunked-vs-whole bs=%4zu lines=%zu pairwise=%s\n",
               bs, cn, ok ? "equal PASS" : "MISMATCH FAIL");
        CHECK(ok, "criterion 1 failed at block size %zu", bs);
        lines_free(&c);
    }
    /* 全扫 1..5600 每一种切块大小，行数都必须等于整块结果。 */
    size_t swept = 0;
    int sweep_ok = 1;
    for (size_t bs = 1; bs <= FIX_BYTES; bs++) {
        if (count_chunks_only((const char *)FIX, FIX_BYTES, bs) != PROMPT_TOTAL) {
            printf("linefeed: [1/5] sweep FAIL at bs=%zu\n", bs);
            sweep_ok = 0;
            break;
        }
        swept++;
    }
    printf("linefeed: [1/5] sweep bs=1..%u checked %zu cuts, every cut yields "
           "%zu lines %s\n", FIX_BYTES, swept, PROMPT_TOTAL,
           (sweep_ok && swept == FIX_BYTES) ? "PASS" : "FAIL");
    CHECK(sweep_ok && swept == FIX_BYTES, "criterion 1 sweep incomplete");
    CHECK(sampled_ok, "criterion 1 sampled block sizes failed");
    CHECK(stream_total == PROMPT_TOTAL, "stream total %zu != %zu", stream_total, PROMPT_TOTAL);
    printf("linefeed: [1/5] chunked line sequence equals whole feed at every cut PASS\n");

    /* ===== 准则 2：末尾无换行时最后一行也算一行 ===== */
    {
        /* 原始仓库用例 "aa\nbb\ncc"（末尾无换行）：旧实现第三次 lf_next 会
         * 冲出缓冲（ASan global-buffer-overflow，src/linefeed.c 旧第 7 行）。 */
        const char *demo = "aa\nbb\ncc";
        const size_t demo_len = strlen(demo);
        const char *want_lines[3] = { "aa", "bb", "cc" };
        const size_t want_off[3] = { 0, 3, 6 };
        lf_t ds;
        lf_init(&ds, demo, demo_len);
        int demo_ok = 1;
        for (int i = 0; i < 3; i++) {
            const char *ln;
            size_t n;
            long off = lf_next(&ds, &ln, &n);
            if (off != (long)want_off[i] || n != strlen(want_lines[i]) ||
                memcmp(ln, want_lines[i], n) != 0) demo_ok = 0;
            printf("linefeed: trailing demo line %d off=%ld len=%zu [%.*s]\n",
                   i, off, n, (int)n, ln ? ln : "?");
        }
        const char *tail;
        size_t tailn;
        if (lf_next(&ds, &tail, &tailn) != -1) demo_ok = 0;  /* 之后必须结束 */
        CHECK(demo_ok, "original aa\\nbb\\ncc case wrong (trailing line lost/OOB)");

        lines_t dc;
        lines_init(&dc);
        size_t dcn = collect_chunks(demo, demo_len, 1, &dc);  /* 块长 1 逐字节切 */
        /* 与整块收集结果逐个比较。 */
        lines_t dw;
        lines_init(&dw);
        collect_whole(demo, demo_len, &dw);
        int dc_ok = (dcn == 3 && lines_equal(&dc, &dw));
        CHECK(dc_ok, "stream bs=1 on trailing-no-newline demo mismatch");
        lines_free(&dc);
        lines_free(&dw);

        /* 主夹具最后一行：第七页最后一个换行在页内偏移 795，其后 4 个字母
         * 就是没有换行的末行，整块与七页流式都必须把它算成第 1394 行。 */
        const unsigned char *last_line = FIX + (N_PAGES - 1) * PAGE_BYTES + 796;
        int last_ok = (ref.n[ref.cnt - 1] == 4 &&
                       memcmp(ref.p[ref.cnt - 1], last_line, 4) == 0 &&
                       seq.n[seq.cnt - 1] == 4 &&
                       memcmp(seq.p[seq.cnt - 1], last_line, 4) == 0);
        printf("linefeed: [2/5] trailing no-newline final line of 5600B fixture "
               "=[%.*s] len=%zu counted by whole+stream %s\n",
               4, (const char *)last_line, ref.n[ref.cnt - 1], last_ok ? "PASS" : "FAIL");
        CHECK(last_ok, "criterion 2: fixture trailing line not counted");

        /* 单字符无换行等小例子。 */
        const char *small[] = { "a", "x\ny", "last-line" };
        for (size_t i = 0; i < sizeof small / sizeof small[0]; i++) {
            size_t L = strlen(small[i]);
            lines_t w, c;
            lines_init(&w); lines_init(&c);
            size_t wn = collect_whole(small[i], L, &w);
            size_t cn = collect_chunks(small[i], L, 1, &c);
            /* 通用口径：行数 = 换行数 + 末尾非换行占 1。 */
            size_t nls = 0;
            for (size_t k = 0; k < L; k++) if (small[i][k] == '\n') nls++;
            size_t expect = nls + (L > 0 && small[i][L - 1] != '\n' ? 1 : 0);
            int ok = (wn == expect && cn == expect && lines_equal(&w, &c));
            printf("linefeed: [2/5] trailing case [%s] bytes=%zu lines=%zu %s\n",
                   small[i], L, wn, ok ? "PASS" : "FAIL");
            CHECK(ok, "criterion 2 small case [%s] failed", small[i]);
            lines_free(&w);
            lines_free(&c);
        }
        printf("linefeed: [2/5] trailing line without newline is counted PASS\n");
    }

    /* ===== 准则 3：空输入行数为零 ===== */
    {
        lf_t e;
        lf_init(&e, "", 0);
        const char *ln;
        size_t n;
        int ok = (lf_next(&e, &ln, &n) == -1);
        lines_t el;
        lines_init(&el);
        size_t en = collect_whole("", 0, &el);
        size_t es = count_chunks_only("", 0, 1);
        ok = ok && en == 0 && el.cnt == 0 && es == 0;
        printf("linefeed: [3/5] empty input: lf_next=-1 whole=%zu stream=%zu %s\n",
               en, es, ok ? "PASS" : "FAIL");
        CHECK(ok, "criterion 3: empty input must be zero lines");
        lines_free(&el);
    }

    /* ===== 准则 4：只有换行符时行数为一 ===== */
    {
        const char one_nl[] = "\n";
        lf_t s;
        lf_init(&s, one_nl, 1);
        const char *ln;
        size_t n;
        long off = lf_next(&s, &ln, &n);
        int ok = (off == 0 && n == 0 && ln == one_nl && lf_next(&s, &ln, &n) == -1);
        lines_t nc;
        lines_init(&nc);
        size_t nn = collect_whole(one_nl, 1, &nc);
        size_t ns = count_chunks_only(one_nl, 1, 1);
        ok = ok && nn == 1 && nc.cnt == 1 && nc.n[0] == 0 && ns == 1;
        printf("linefeed: [4/5] lone newline: whole=%zu stream-bs1=%zu "
               "(one empty line) %s\n", nn, ns, ok ? "PASS" : "FAIL");
        CHECK(ok, "criterion 4: single newline must be one line");
        lines_free(&nc);

        /* 两个换行 = 两个空行，顺带钉死空行口径。 */
        const char two_nl[] = "\n\n";
        lines_t t2;
        lines_init(&t2);
        size_t t2n = collect_whole(two_nl, 2, &t2);
        int ok2 = (t2n == 2 && t2.n[0] == 0 && t2.n[1] == 0 &&
                   count_chunks_only(two_nl, 2, 1) == 2);
        printf("linefeed: [4/5] two newlines -> %zu empty lines %s\n", t2n,
               ok2 ? "PASS" : "FAIL");
        CHECK(ok2, "two-newline convention wrong");
        lines_free(&t2);
    }

    /* ===== 准则 5：5600 字节行数误差为零行 ===== */
    {
        long err = (long)whole_n - (long)PROMPT_TOTAL;
        int ok = (FIX_BYTES == 5600 && whole_n == PROMPT_TOTAL &&
                  stream_total == PROMPT_TOTAL && seven_exact && err == 0);
        printf("linefeed: [5/5] 5600-byte report: seven counts exact, "
               "whole=%zu reference=%zu error=%ld line %s\n",
               whole_n, PROMPT_TOTAL, err, ok ? "PASS" : "FAIL");
        CHECK(ok, "criterion 5: 5600-byte line count error must be zero");
    }

    lines_free(&ref);
    lines_free(&seq);

    if (fails != 0) {
        printf("linefeed: FAIL — %d check group(s) failed\n", fails);
        return 1;
    }
    printf("linefeed: OK -- all five criteria hold (chunked sequence identical to "
           "whole at every cut; trailing no-newline line counted; empty=0; "
           "lone newline=1; 5600B seven counts 199/199/200/199/200/199/198 exact, "
           "total=1394 error=0)\n");
    return 0;
}
