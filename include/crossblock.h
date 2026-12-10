#include <stddef.h>
/* 跨块：一个记录被切在两个块里。 */
typedef struct { char a[32]; size_t alen; char b[32]; size_t blen; } cb_t;
size_t cb_join(const cb_t *s, char *out, size_t cap);

/*
 * 流式重组：服务端按分片读出固定大小的块，记录是定长的，一条记录
 * 可能落在两到三个块里。carry 保存上一块结尾处不足一条记录的零头，
 * 下一块到来后先与零头拼起来再按记录长度切分。
 * 内部缓冲为定长数组、不做堆分配，支持的记录长度上限 32 字节。
 */
typedef struct {
    unsigned char carry[64];
    size_t clen;
    size_t reclen;
} cb_asm_t;

typedef void (*cb_record_fn)(void *ctx, const unsigned char *rec, size_t len);

void cb_asm_init(cb_asm_t *s, size_t reclen);
/* 喂入一个块；每凑齐一条记录就回调一次。返回累计吐出的记录数。 */
size_t cb_feed(cb_asm_t *s, const unsigned char *blk, size_t blen,
               cb_record_fn fn, void *ctx);
/* 流结束时处理零头：对齐时零头为空、返回零；否则把残余字节回调出去。 */
size_t cb_flush(cb_asm_t *s, cb_record_fn fn, void *ctx);
