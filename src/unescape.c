#include "unescape.h"

size_t unescape(const char *in, size_t n, char *out, size_t cap) {
    size_t k = 0, i = 0;
    while (i < n) {
        if (in[i] == '\\') {
            /* 末尾只剩一个孤立反斜杠：没有下一个字符可转义，丢弃它并结束，
             * 也绝不能去读 in[i+1]。 */
            if (i + 1 >= n) break;
            char e = in[i + 1];
            char mapped;
            switch (e) {
                case 'n':  mapped = '\n'; break;
                case 't':  mapped = '\t'; break;
                case 'r':  mapped = '\r'; break;
                case '\\': mapped = '\\'; break;
                case '"':  mapped = '"';  break;
                case '\'': mapped = '\''; break;
                default:   mapped = e;    break;  /* 未知转义保留其后的字符 */
            }
            if (k < cap) out[k++] = mapped;
            i += 2;
        } else {
            if (k < cap) out[k++] = in[i];
            i++;
        }
    }
    return k;
}
