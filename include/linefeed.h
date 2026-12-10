#ifndef LINEFEED_H
#define LINEFEED_H

#include <stddef.h>

/* 行切分：从一块连续缓冲里找下一个换行。
 * 计数约定（题面五条的口径）：
 *  - 一行以 '\n' 结束，行内容不含换行符；
 *  - 缓冲末尾没有 '\n' 时，最后那段也算一行；
 *  - 空输入行数为 0；
 *  - 只有一个 '\n' 时产出一行空行，行数为 1。 */
typedef struct { const char *buf; size_t len; size_t pos; } lf_t;
void lf_init(lf_t *s, const char *buf, size_t len);
/* 成功返回本行起始偏移（>=0）并填 line/linelen；没有更多行时返回 -1。
 * 扫描严格限制在 [0,len) 内，末行无换行时 linelen 取到缓冲末尾，不越界。 */
long lf_next(lf_t *s, const char **line, size_t *linelen);

/*
 * 流式行切分：字节按任意大小的切块到达（上报文件分块读、服务端切块写库），
 * 一行被切在两个块里时只在它的换行到达时产出一次，绝不在块边界重复计数或丢掉。
 * 用法：
 *   lf_stream_init(&s);
 *   每来一块：lf_stream_feed(&s, p, n); 然后 while (lf_stream_next(...)==1) 取行；
 *   全部喂完：lf_stream_eof(&s); 再排空一次，冲刷末尾没有换行的残行；
 *   lf_stream_free(&s);
 * 约定与 lf_next 完全一致，因此任意切块下的行序列都与整块喂 lf_next 逐个相等。
 */
typedef struct {
    char  *data;     /* 已追加但尚未切完的字节（残行 + 新块） */
    size_t len;      /* data 中有效字节数 */
    size_t pos;      /* 下一次扫描的起点 */
    char  *line;     /* 最近一次产出的行的 NUL 终止副本 */
    size_t linelen;  /* 该行长度（不含结尾 NUL，也不含 '\n'） */
    size_t cap;      /* data 容量 */
    size_t lines;    /* 累计产出的行数（含 EOF 冲刷的末行） */
    int    eof;      /* 输入是否已结束 */
} lf_stream_t;

void lf_stream_init(lf_stream_t *s);
void lf_stream_free(lf_stream_t *s);
/* 追加一块到达字节；返回 0 成功，-1 参数错误或内存不足。 */
int  lf_stream_feed(lf_stream_t *s, const void *p, size_t n);
/* 声明输入结束；之后 lf_stream_next 会把末尾无换行的残行作为最后一行交出。 */
void lf_stream_eof(lf_stream_t *s);
/* 取下一行：返回 1 得到一行（*line 指向内部副本，仅到下一次 next/free 前有效，
 * 调用方应立即拷贝）；返回 0 表示当前没有完整行（继续 feed，或已结束且排空）；
 * 返回 -1 表示参数错误或内存不足。 */
int  lf_stream_next(lf_stream_t *s, const char **line, size_t *linelen);

#endif /* LINEFEED_H */
