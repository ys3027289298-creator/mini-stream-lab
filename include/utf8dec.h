#include <stddef.h>
#include <stdint.h>

/* UTF-8 解码：一个事件一个事件出。严格按 RFC 3629 校验，
   过长编码、代理区间、超出 U+10FFFF、非法首字节、残缺或非法续字节
   都带明确状态，不能当成合法码点写进库或送到前端。 */

enum {
    U8_OK = 0,        /* 合法码点，*cp 有效 */
    U8_BAD_LEAD = 1,  /* 非法首字节：该字节本身不能开头，只跳过这 1 字节 */
    U8_BAD_CONT = 2,  /* 续字节非法，或序列在缓冲/流末尾残缺 */
    U8_OVERLONG = 3,  /* 过长编码（E0/F0 的首续字节取值过小） */
    U8_SURROGATE = 4, /* 码点落在代理区间 U+D800..U+DFFF，标记为非法 */
    U8_TOO_LARGE = 5  /* 码点超过 U+10FFFF */
};

#define U8_END (-1)

/* 残缺序列在最终报错时给出的替换码点。 */
#define U8_REPLACEMENT 0xFFFDu

/* 整块缓冲上的前向解码器，保留旧的 u8_init/u8_next 用法。 */
typedef struct {
    const unsigned char *buf;
    size_t len;
    size_t pos;
    int status;        /* 最近一次事件的状态（U8_OK..U8_TOO_LARGE） */
    size_t bad_lead;   /* 累计跳过的非法首字节数 */
    size_t invalid;    /* 累计非法事件数 */
    size_t surrogate;  /* 累计代理区间码点数 */
} u8_t;

void u8_init(u8_t *s, const unsigned char *buf, size_t len);

/* 解下一个事件：返回 U8_OK..U8_TOO_LARGE；缓冲读完返回 U8_END。
   非法事件时 *cp 仍给出按位拼出的值（非法首字节时就是该字节），
   调用方必须看返回值或 s->status 判定合法性。 */
int u8_step(u8_t *s, uint32_t *cp);

/* 旧接口：返回当前事件在缓冲中的起始偏移（>=0），流尽返回 -1。 */
long u8_next(u8_t *s, uint32_t *cp);

/*
 * 增量流解码器：上报文件按任意大小的块读出，内部是逐字节状态机，
 * 块尾被切开的多字节序列只保留解析状态，下一块到达后继续拼。
 * 与 u8_step 共用同一套首字节/续字节/范围判定和恢复口径，
 * 所以无论怎么切，事件序列（码点、状态、偏移）都和整块解一致。
 * 无堆分配。
 */
typedef struct {
    unsigned char lead;     /* 当前序列首字节；0 表示处在边界 */
    unsigned char want;     /* 当前序列应有的总字节数（1..4） */
    unsigned char got;      /* 已收到的字节数（含首字节） */
    uint32_t cp;            /* 当前序列已拼出的码点 */
    size_t seq_off;         /* 当前序列首字节在逻辑流中的偏移 */
    size_t total;           /* 已喂入的字节总数 */
    size_t events;          /* 回调事件总数 */
    size_t ok;              /* 合法码点数 */
    size_t bad_lead;        /* 非法首字节跳过数 */
    size_t invalid;         /* 非法事件数 */
    size_t surrogate;       /* 代理区间码点数 */
} u8stream_t;

typedef void (*u8_event_fn)(void *ctx, uint32_t cp, int status, size_t off);

void   u8_stream_init(u8stream_t *st);
/* 喂入一个块；每解出一个事件回调一次，off 是事件在逻辑流中的起始偏移。
   返回本次回调的事件数。 */
size_t u8_stream_feed(u8stream_t *st, const unsigned char *blk, size_t n,
                      u8_event_fn fn, void *ctx);
/* 文件读完：状态机里仍未凑齐的残序列作为一个 U8_BAD_CONT 事件交出。 */
size_t u8_stream_flush(u8stream_t *st, u8_event_fn fn, void *ctx);
