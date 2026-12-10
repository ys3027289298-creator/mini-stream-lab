#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "utf8dec.h"

/* 事件日志：把一次解码产出的每个事件（码点、状态、起始偏移）记下来，
   供“分块解”与“整块解”逐个比对。 */
typedef struct {
    uint32_t *cp;
    int      *st;
    size_t   *off;
    size_t    n, cap;
} evlog_t;

static void ev_add(evlog_t *l, uint32_t cp, int st, size_t off) {
    if (l->n == l->cap) {
        size_t nc = l->cap ? l->cap * 2 : 64;
        l->cp = realloc(l->cp, nc * sizeof(*l->cp));
        l->st = realloc(l->st, nc * sizeof(*l->st));
        l->off = realloc(l->off, nc * sizeof(*l->off));
        if (!l->cp || !l->st || !l->off) { fprintf(stderr, "oom\n"); exit(2); }
        l->cap = nc;
    }
    l->cp[l->n] = cp;
    l->st[l->n] = st;
    l->off[l->n] = off;
    l->n++;
}

static void ev_cb(void *ctx, uint32_t cp, int st, size_t off) {
    ev_add((evlog_t *)ctx, cp, st, off);
}

static void ev_free(evlog_t *l) {
    free(l->cp); free(l->st); free(l->off);
    memset(l, 0, sizeof(*l));
}

/* 整块解：直接用 u8_step 遍历完整缓冲，作为基准。 */
static evlog_t decode_whole(const unsigned char *b, size_t n) {
    evlog_t l = {0};
    u8_t d;
    u8_init(&d, b, n);
    uint32_t cp;
    for (;;) {
        size_t off = d.pos;
        int st = u8_step(&d, &cp);
        if (st == U8_END) break;
        ev_add(&l, cp, st, off);
    }
    return l;
}

/* 按固定块长分块喂给增量流，最后 flush 残尾。 */
static evlog_t decode_chunks(const unsigned char *b, size_t n, size_t bs) {
    evlog_t l = {0};
    u8stream_t s;
    u8_stream_init(&s);
    size_t i = 0;
    while (i < n) {
        size_t k = n - i;
        if (k > bs) k = bs;
        u8_stream_feed(&s, b + i, k, ev_cb, &l);
        i += k;
    }
    u8_stream_flush(&s, ev_cb, &l);
    return l;
}

/* 只在 p 处切一刀：前缀、后缀各作为一个块。 */
static evlog_t decode_two(const unsigned char *b, size_t n, size_t p) {
    evlog_t l = {0};
    u8stream_t s;
    u8_stream_init(&s);
    u8_stream_feed(&s, b, p, ev_cb, &l);
    u8_stream_feed(&s, b + p, n - p, ev_cb, &l);
    u8_stream_flush(&s, ev_cb, &l);
    return l;
}

static int logs_equal(const evlog_t *a, const evlog_t *b) {
    if (a->n != b->n) return 0;
    for (size_t i = 0; i < a->n; i++) {
        if (a->cp[i] != b->cp[i] || a->st[i] != b->st[i] ||
            a->off[i] != b->off[i])
            return 0;
    }
    return 1;
}

static size_t count_ok(const evlog_t *l) {
    size_t k = 0;
    for (size_t i = 0; i < l->n; i++) if (l->st[i] == U8_OK) k++;
    return k;
}

/* 切分点 p 是否落在一个三字节汉字序列内部。 */
static int cut_inside_han(const unsigned char *b, size_t p) {
    if (p == 0 || (b[p] & 0xC0) != 0x80) return 0;
    if ((b[p - 1] & 0xF0) == 0xE0) return 1;                 /* 切在首字节后 */
    if (p >= 2 && (b[p - 1] & 0xC0) == 0x80 &&
        (b[p - 2] & 0xF0) == 0xE0) return 1;                 /* 切在第二字节后 */
    return 0;
}

/* 切分点 p 是否在两个 ASCII 字母之间。 */
static int cut_between_letters(const unsigned char *b, size_t p) {
    if (p == 0) return 0;
    unsigned char a = b[p - 1], c = b[p];
    int la = (a >= 'A' && a <= 'Z') || (a >= 'a' && a <= 'z');
    int lc = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    return la && lc;
}

int main(void) {
    int fail = 0;

    /* 0. 仓库原用例："A" + 中(U+4E2D)，旧接口 u8_next 的偏移与码点契约。 */
    {
        const unsigned char s[] = {0x41, 0xE4, 0xB8, 0xAD, 0};
        u8_t d;
        uint32_t cp;
        u8_init(&d, s, 4);
        long o0 = u8_next(&d, &cp);
        long o1 = u8_next(&d, &cp);
        printf("utf8dec: legacy offsets=%ld,%ld second cp U+%04X (expect U+4E2D)\n",
               o0, o1, cp);
        if (o0 != 0 || o1 != 1 || cp != 0x4E2D) {
            printf("utf8dec: FAIL 旧接口三字节序列或偏移错误\n"); fail = 1;
        }
        u8_init(&d, s, 4);
        int seen = 0;
        while (u8_next(&d, &cp) >= 0) {
            printf("utf8dec: U+%04X\n", cp);
            seen++;
        }
        if (seen != 2) { printf("utf8dec: FAIL 原用例码点个数=%d (expect 2)\n", seen); fail = 1; }
    }

    /* 1. 第三条：两/三/四字节序列各解出正确码点；四字节在块长 1 的
          最坏切分下也要逐位拼对。 */
    struct cp_case { const unsigned char *b; size_t n; uint32_t expect; const char *name; };
    const unsigned char c_e9[] = {0xC3, 0xA9};                 /* é U+00E9 */
    const unsigned char c_a9[] = {0xC2, 0xA9};                 /* © U+00A9 */
    const unsigned char c_4e2d[] = {0xE4, 0xB8, 0xAD};         /* 中 */
    const unsigned char c_6d4b[] = {0xE6, 0xB5, 0x8B};         /* 测 */
    const unsigned char c_2603[] = {0xE2, 0x98, 0x83};         /* ☃ */
    const unsigned char c_20ac[] = {0xE2, 0x82, 0xAC};         /* € */
    const unsigned char c_1f600[] = {0xF0, 0x9F, 0x98, 0x80}; /* 😀 U+1F600 */
    const unsigned char c_1f34d[] = {0xF0, 0x9F, 0x8D, 0x8D}; /* 🍍 U+1F34D */
    const unsigned char c_1d565[] = {0xF0, 0x9D, 0x95, 0xA5}; /* 𝕥 */
    const unsigned char c_10ffff[] = {0xF4, 0x8F, 0xBF, 0xBF}; /* U+10FFFF */
    const struct cp_case cases[] = {        {c_e9, 2, 0x00E9, "2B e-acute"},
        {c_a9, 2, 0x00A9, "2B copyright"},
        {c_4e2d, 3, 0x4E2D, "3B zhong"},
        {c_6d4b, 3, 0x6D4B, "3B ce"},
        {c_2603, 3, 0x2603, "3B snowman"},
        {c_20ac, 3, 0x20AC, "3B euro"},
        {c_1f600, 4, 0x1F600, "4B grin"},
        {c_1f34d, 4, 0x1F34D, "4B pineapple"},
        {c_1d565, 4, 0x1D565, "4B math-t"},
        {c_10ffff, 4, 0x10FFFF, "4B max-scalar"},
    };
    int cp_fails = 0;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const struct cp_case *c = &cases[i];
        u8_t d;
        uint32_t cp = 0;
        u8_init(&d, c->b, c->n);
        int st = u8_step(&d, &cp);
        int end = u8_step(&d, &cp);
        evlog_t chunked = decode_chunks(c->b, c->n, 1);
        int ok = (st == U8_OK && cp == c->expect && d.pos == c->n &&
                  end == U8_END && chunked.n == 1 &&
                  chunked.st[0] == U8_OK && chunked.cp[0] == c->expect &&
                  chunked.off[0] == 0);
        printf("utf8dec: %-14s U+%04lX %s\n", c->name,
               (unsigned long)c->expect, ok ? "OK" : "FAIL");
        if (!ok) {
            printf("utf8dec: FAIL %s 解错 st=%d cp=U+%04X pos=%zu end=%d\n",
                   c->name, st, cp, d.pos, end);
            fail = 1;
            cp_fails++;
        }
        ev_free(&chunked);
    }
    printf("utf8dec: 两/三/四字节序列共 %zu 例，%s（含块长 1 切分）\n",
           sizeof(cases) / sizeof(cases[0]),
           cp_fails ? "存在解错" : "全部解出正确码点");

    /* 2. 第四条：非法首字节被跳过、只前进 1，绝不当成两字节吞掉后续。 */
    {
        unsigned char b[] = {0x80};
        u8_t d; uint32_t cp;
        u8_init(&d, b, 1);
        int st = u8_step(&d, &cp);
        if (st != U8_BAD_LEAD || d.pos != 1 || d.bad_lead != 1 ||
            u8_step(&d, &cp) != U8_END) {
            printf("utf8dec: FAIL 裸续字节 0x80 未按非法首字节跳过\n"); fail = 1;
        }
    }
    {
        unsigned char b[] = {0x80, 'A'};
        evlog_t w = decode_whole(b, sizeof b);
        evlog_t c = decode_chunks(b, sizeof b, 1);
        int ok = w.n == 2 && w.st[0] == U8_BAD_LEAD && w.off[0] == 0 &&
                 w.cp[0] == 0x80 && w.st[1] == U8_OK && w.cp[1] == 'A' &&
                 w.off[1] == 1 && logs_equal(&w, &c);
        printf("utf8dec: illegal-lead 0x80 before A -> skip@0, A U+0041@1 %s\n",
               ok ? "OK" : "FAIL");
        if (!ok) fail = 1;
        ev_free(&w); ev_free(&c);
    }
    {
        unsigned char b[] = {0xBF, 0xE4, 0xB8, 0xAD};
        evlog_t w = decode_whole(b, sizeof b);
        int ok = w.n == 2 && w.st[0] == U8_BAD_LEAD && w.off[0] == 0 &&
                 w.st[1] == U8_OK && w.cp[1] == 0x4E2D && w.off[1] == 1;
        printf("utf8dec: illegal-lead 0xBF before 中 -> 中 stays U+4E2D@1 %s\n",
               ok ? "OK" : "FAIL");
        if (!ok) fail = 1;
        ev_free(&w);
    }
    {
        /* C0 80 是过长的 U+0000：C0 本身是非法首字节，只跳 1；
           旧的 (c&0xE0)==0xC0 分支会把它当两字节解成 U+0000 并前进 2。 */
        unsigned char b[] = {0xC0, 0x80};
        evlog_t w = decode_whole(b, sizeof b);
        int ok = w.n == 2 && w.st[0] == U8_BAD_LEAD && w.st[1] == U8_BAD_LEAD &&
                 w.off[0] == 0 && w.off[1] == 1 && count_ok(&w) == 0;
        printf("utf8dec: overlong C0 80 -> two skipped leads, no U+0000 %s\n",
               ok ? "OK" : "FAIL");
        if (!ok) fail = 1;
        ev_free(&w);
    }
    {
        /* F8 是旧五字节序列首字节，现在按非法首字节逐个跳过，
           事件偏移必须是 0,1,2,3,4，证明每次只前进 1。 */
        unsigned char b[] = {0xF8, 0x80, 0x80, 0x80, 0x80};
        evlog_t w = decode_whole(b, sizeof b);
        int ok = w.n == 5;
        for (size_t i = 0; ok && i < 5; i++)
            if (w.st[i] != U8_BAD_LEAD || w.off[i] != i) ok = 0;
        printf("utf8dec: illegal-lead F8 + four cont bytes -> offsets 0..4 %s\n",
               ok ? "OK" : "FAIL");
        if (!ok) fail = 1;
        ev_free(&w);
    }
    {
        unsigned char b[] = {'A', 0x80, 0xE4, 0xB8, 0xAD, 'B'};
        evlog_t w = decode_whole(b, sizeof b);
        int ok = w.n == 4 &&
                 w.cp[0] == 'A' && w.off[0] == 0 &&
                 w.st[1] == U8_BAD_LEAD && w.off[1] == 1 &&
                 w.cp[2] == 0x4E2D && w.off[2] == 2 &&
                 w.cp[3] == 'B' && w.off[3] == 5;
        printf("utf8dec: A 0x80 中 B -> neighbors intact, bad lead consumed once %s\n",
               ok ? "OK" : "FAIL");
        if (!ok) fail = 1;
        ev_free(&w);
    }

    /* 3. 第五条：代理区间码点被标为非法。 */
    {
        const unsigned char hi[] = {0xED, 0xA0, 0x80}; /* U+D800 */
        const unsigned char lo[] = {0xED, 0xBF, 0xBF}; /* U+DFFF */
        u8_t d; uint32_t cp;
        u8_init(&d, hi, sizeof hi);
        int st1 = u8_step(&d, &cp);
        u8_init(&d, lo, sizeof lo);
        int st2 = u8_step(&d, &cp);
        int ok = st1 == U8_SURROGATE && cp == 0xDFFF && st2 == U8_SURROGATE;
        /* 上面第二次调用把 cp 覆盖成 DFFF；分别再验一次 D800。 */
        u8_init(&d, hi, sizeof hi);
        u8_step(&d, &cp);
        ok = ok && cp == 0xD800 && d.surrogate == 1;
        printf("utf8dec: surrogate ED A0 80=U+D800 / ED BF BF=U+DFFF marked U8_SURROGATE %s\n",
               ok ? "OK" : "FAIL");
        if (!ok) fail = 1;
    }
    {
        /* A + 代理高代理 + 中 + 代理低代理 + Z：合法序列不受牵连，
           两个代理事件带标记，且不出现在合法码点序列里。 */
        unsigned char b[] = {
            'A',
            0xED, 0xA0, 0x80,
            0xE4, 0xB8, 0xAD,
            0xED, 0xBF, 0xBF,
            'Z'
        };
        evlog_t w = decode_whole(b, sizeof b);
        u8_t d; uint32_t cp;
        u8_init(&d, b, sizeof b);
        while (u8_step(&d, &cp) != U8_END) { }
        int ok = w.n == 5 && count_ok(&w) == 3 &&
                 w.st[0] == U8_OK && w.cp[0] == 0x41 && w.off[0] == 0 &&
                 w.st[1] == U8_SURROGATE && w.cp[1] == 0xD800 && w.off[1] == 1 &&
                 w.st[2] == U8_OK && w.cp[2] == 0x4E2D && w.off[2] == 4 &&
                 w.st[3] == U8_SURROGATE && w.cp[3] == 0xDFFF && w.off[3] == 7 &&
                 w.st[4] == U8_OK && w.cp[4] == 0x5A && w.off[4] == 10 &&
                 d.surrogate == 2 && d.invalid == 2;
        /* 块长 1/2/3 以及每一个切分点，代理标记都必须与整块解一致。 */
        for (size_t bs = 1; bs <= 3 && ok; bs++) {
            evlog_t c = decode_chunks(b, sizeof b, bs);
            ok = logs_equal(&w, &c);
            ev_free(&c);
        }
        for (size_t p = 1; p < sizeof b && ok; p++) {
            evlog_t c = decode_two(b, sizeof b, p);
            ok = logs_equal(&w, &c);
            ev_free(&c);
        }
        printf("utf8dec: mixed A<surrogate>中<surrogate>Z -> 3 ok + 2 marked, splits identical %s\n",
               ok ? "OK" : "FAIL");
        if (!ok) fail = 1;
        ev_free(&w);
    }

    /* 4. 题面这批文本：构造 2400 字节的混合语料（ASCII 字母、三字节汉字、
          四字节 emoji、标点、换行），作为“上报文件”的代表。 */
    static unsigned char corpus[4096];
    size_t clen_all = 0;
    const char *unit = "采样文本：中文汉字 ABC 字母混合 \xF0\x9F\x98\x80\xF0\x9F\x8D\x8D 2026\n";
    for (int i = 0; i < 40; i++) {
        size_t ul = strlen(unit);
        memcpy(corpus + clen_all, unit, ul);
        clen_all += ul;
    }
    const char *tail = "最终验收通过。";
    memcpy(corpus + clen_all, tail, strlen(tail));
    clen_all += strlen(tail);
    while (clen_all < 2400) corpus[clen_all++] = 'x';
    if (clen_all != 2400) {
        printf("utf8dec: FAIL 语料长度=%zu (expect 2400)\n", clen_all);
        fail = 1;
    }
    evlog_t whole = decode_whole(corpus, clen_all);
    printf("utf8dec: corpus bytes=%zu whole events=%zu ok=%zu invalid=%zu surrogate=%zu\n",
           clen_all, whole.n, count_ok(&whole),
           whole.n - count_ok(&whole), (size_t)0);
    if (whole.n != count_ok(&whole) || whole.n == 0) {
        printf("utf8dec: FAIL 主语料应全部是合法 UTF-8\n"); fail = 1;
    }

    /* 5. 采样：恰好 5 个切在汉字中间的位置、2 个切在字母之间的位置，
          每个切法都要求两段流式解与整块解逐个相等、个数误差为零。 */
    size_t han_cuts[8];
    size_t n_han = 0;
    for (size_t p = 1; p < clen_all && n_han < 5; p++) {
        if (cut_inside_han(corpus, p)) han_cuts[n_han++] = p;
    }
    size_t letter_cuts[8];
    size_t n_letter = 0;
    for (size_t p = 1; p < clen_all && n_letter < 2; p++) {
        if (cut_between_letters(corpus, p)) letter_cuts[n_letter++] = p;
    }
    printf("utf8dec: sampled cuts: %zu Han-interior, %zu letter-boundary\n",
           n_han, n_letter);
    if (n_han != 5 || n_letter != 2) {
        printf("utf8dec: FAIL 采样切分点数量不符（需要 5+2）\n"); fail = 1;
    }
    for (size_t i = 0; i < n_han; i++) {
        evlog_t two = decode_two(corpus, clen_all, han_cuts[i]);
        int ok = logs_equal(&whole, &two) && two.n == whole.n;
        printf("utf8dec: Han-cut #%zu p=%zu: chunked=%zu whole=%zu diff=%zu %s\n",
               i + 1, han_cuts[i], two.n, whole.n,
               two.n > whole.n ? two.n - whole.n : whole.n - two.n,
               ok ? "IDENTICAL" : "FAIL");
        if (!ok) fail = 1;
        ev_free(&two);
    }
    for (size_t i = 0; i < n_letter; i++) {
        evlog_t two = decode_two(corpus, clen_all, letter_cuts[i]);
        int ok = logs_equal(&whole, &two) && two.n == whole.n;
        printf("utf8dec: letter-cut #%zu p=%zu: chunked=%zu whole=%zu diff=0 %s\n",
               i + 1, letter_cuts[i], two.n, whole.n, ok ? "IDENTICAL" : "FAIL");
        if (!ok) fail = 1;
        ev_free(&two);
    }

    /* 6. 任意切分：主语料的每一个单点切分（2399 刀）都与整块解相等；
          再扫一组块长做多块喂入。 */
    int cuts_ok = 1;
    size_t cut_checked = 0;
    for (size_t p = 1; p < clen_all; p++) {
        evlog_t two = decode_two(corpus, clen_all, p);
        cut_checked++;
        if (!logs_equal(&whole, &two)) {
            printf("utf8dec: FAIL 单点切分 p=%zu 与整块解不一致\n", p);
            fail = 1;
            cuts_ok = 0;
            ev_free(&two);
            break;
        }
        ev_free(&two);
    }
    printf("utf8dec: every single cut p=1..%zu checked=%zu -> %s\n",
           clen_all - 1, cut_checked, cuts_ok ? "all identical" : "MISMATCH");

    static const size_t bs_list[] = {1, 2, 3, 4, 5, 7, 8, 13, 16, 31, 32, 63, 64,
                                   127, 128, 255, 256, 512, 1000, 1200, 2399, 2400, 4096};
    int bs_ok = 1;
    for (size_t i = 0; i < sizeof(bs_list) / sizeof(bs_list[0]); i++) {
        evlog_t c = decode_chunks(corpus, clen_all, bs_list[i]);
        if (!logs_equal(&whole, &c)) {
            printf("utf8dec: FAIL 块长 %zu 下事件序列与整块解不一致\n", bs_list[i]);
            fail = 1;
            bs_ok = 0;
        }
        ev_free(&c);
    }
    printf("utf8dec: block-size sweep %zu sizes (1..4096) -> %s\n",
           sizeof(bs_list) / sizeof(bs_list[0]), bs_ok ? "all identical" : "MISMATCH");
    ev_free(&whole);

    /* 7. 非法语料（非法首字节、过长、代理、超范围、坏续字节、末尾残缺）
          在块长 1..12 与每一个单点切分下，事件序列也必须与整块解完全一致，
          证明错误标记在任意切分下不漂移、不丢字节。 */
    static const unsigned char bad[] = {
        'A',
        0x80,
        0xC0, 0x80,
        0xE4, 0xB8, 0xAD,
        0xED, 0xA0, 0x80,
        0xF0, 0x9F, 0x98, 0x80,
        0xED, 0xBF, 0xBF,
        0xE0, 0x80, 0x80,
        0xF4, 0x90, 0x80, 0x80,
        0xF8, 0x80, 0x80, 0x80, 0x80,
        0xE4, 0xB8, 0x41,
        0xF0, 0x9F, 0x98
    };
    evlog_t bad_whole = decode_whole(bad, sizeof bad);
    int bad_ok = 1;
    for (size_t bs = 1; bs <= 12; bs++) {
        evlog_t c = decode_chunks(bad, sizeof bad, bs);
        if (!logs_equal(&bad_whole, &c)) {
            printf("utf8dec: FAIL 非法语料块长 %zu 与整块解不一致 (n=%zu vs %zu)\n",
                   bs, c.n, bad_whole.n);
            fail = 1;
            bad_ok = 0;
        }
        ev_free(&c);
    }
    for (size_t p = 1; p < sizeof bad; p++) {
        evlog_t c = decode_two(bad, sizeof bad, p);
        if (!logs_equal(&bad_whole, &c)) {
            printf("utf8dec: FAIL 非法语料切分 p=%zu 与整块解不一致\n", p);
            fail = 1;
            bad_ok = 0;
        }
        ev_free(&c);
    }
    printf("utf8dec: invalid-rich fixture (%zu bytes, %zu events) splits -> %s\n",
           sizeof bad, bad_whole.n, bad_ok ? "all identical" : "MISMATCH");
    ev_free(&bad_whole);

    /* 8. 末尾残缺序列：游标报 U8_BAD_CONT 且不越界；流状态机停在
          序列中途，flush 只交出一次残尾事件，重复 flush 为空。 */
    {
        const unsigned char trunc3[] = {0xE4, 0xB8};
        u8_t d; uint32_t cp;
        u8_init(&d, trunc3, sizeof trunc3);
        int st = u8_step(&d, &cp);
        if (st != U8_BAD_CONT || d.pos != 2 || u8_step(&d, &cp) != U8_END) {
            printf("utf8dec: FAIL 三字节残尾处理错误 st=%d pos=%zu\n", st, d.pos);
            fail = 1;
        }
        const unsigned char trunc4[] = {0xF0, 0x9F, 0x98};
        u8_init(&d, trunc4, sizeof trunc4);
        st = u8_step(&d, &cp);
        if (st != U8_BAD_CONT || d.pos != 3) {
            printf("utf8dec: FAIL 四字节残尾处理错误 st=%d pos=%zu\n", st, d.pos);
            fail = 1;
        }
        u8stream_t s;
        evlog_t l = {0};
        u8_stream_init(&s);
        u8_stream_feed(&s, trunc3, sizeof trunc3, ev_cb, &l);
        /* E4 B8 是三字节序列的前两字节：不产出事件，状态机停在序列中途。 */
        if (l.n != 0 || s.lead != 0xE4 || s.want != 3 || s.got != 2) {
            printf("utf8dec: FAIL 残尾应让状态机停在序列中途 (lead=%02X got=%zu)\n",
                   s.lead, (size_t)s.got);
            fail = 1;
        }
        size_t f1 = u8_stream_flush(&s, ev_cb, &l);
        size_t f2 = u8_stream_flush(&s, ev_cb, &l);
        if (f1 != 1 || l.n != 1 || l.st[0] != U8_BAD_CONT ||
            l.off[0] != 0 || l.cp[0] != 0x138 || f2 != 0 || s.lead != 0) {
            printf("utf8dec: FAIL flush 残尾次数/状态错误 f1=%zu f2=%zu n=%zu\n",
                   f1, f2, l.n);
            fail = 1;
        }
        printf("utf8dec: truncated tails marked U8_BAD_CONT, flush emits once\n");
        ev_free(&l);
    }

    if (fail) {
        printf("utf8dec: FAIL 五条验收条件存在未过项\n");
        return 1;
    }
    printf("utf8dec: OK 五条全部成立（序列逐个相等、个数误差为零、3/4 字节正确、"
           "非法首字节跳过、代理区间标非法）\n");
    return 0;
}
