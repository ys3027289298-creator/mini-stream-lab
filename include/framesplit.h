#include <stddef.h>
/* 帧切分：四字节小端长度头加负载。 */
typedef struct { const unsigned char *buf; size_t len; size_t pos; } fs_t;
void fs_init(fs_t *s, const unsigned char *buf, size_t len);
/* 取下一帧：成功返回帧起始偏移并填 pay/paylen；
   长度头不完整、或声明长度超过剩余字节（截断）时返回 -1，
   绝不会把不足的尾部按整帧交出去。 */
long fs_next(fs_t *s, const unsigned char **pay, size_t *paylen);

/*
 * 流式帧接收器：字节可以按任意大小的切块到达（例如一次 read 的结果）。
 * 线上格式与 fs_next 相同：4 字节小端长度头 + 负载。
 * 长度头为 0 的帧在内部跳过；流结束时仍凑不齐的帧记为截断并拒收。
 * 内部只按实际到达的字节累积，不按长度头声明值预分配。
 */
typedef struct {
    unsigned char *data;        /* 已累积的字节 */
    size_t len;                 /* data 中有效字节数 */
    size_t cap;                 /* data 容量 */
    size_t pos;                 /* 已消费偏移（相对 data） */
    size_t frames;              /* 已完整交付的帧数（零长度头不计） */
    size_t zero_skipped;        /* 长度头为 0 而跳过的次数 */
    size_t truncated;           /* EOF 时发现并拒收的截断帧数 */
    size_t delivered_bytes;     /* 已交付帧占用的线上字节（4 头 + 负载） */
    int eof;                    /* 输入已结束（连接关闭 / 整批喂完） */
    int dead;                   /* 遇到截断后置位，不再产出帧 */
} fs_rx_t;

void fs_rx_init(fs_rx_t *r);
void fs_rx_free(fs_rx_t *r);
/* 追加一块到达字节；返回 0 成功，-1 参数或分配失败。 */
int  fs_rx_feed(fs_rx_t *r, const void *p, size_t n);
/* 声明输入结束。 */
void fs_rx_eof(fs_rx_t *r);
/*
 * 取下一完整帧。
 * 返回 1：得到一帧，*pay 指向内部缓冲、*paylen 为负载长度；
 *         指针只在下次 fs_rx_feed/fs_rx_free 之前有效，调用方应立即拷贝。
 * 返回 0：当前没有完整帧，继续 feed 即可；若已 eof 且尾部是残帧，
 *         r->truncated 已加一、r->dead 置位。
 * 返回 -1：参数错误。
 */
int  fs_rx_next(fs_rx_t *r, const unsigned char **pay, size_t *paylen);
