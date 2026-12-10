#include "unescape.h"

static char unescape_one(char c) {
    switch (c) {
    case 'n':  return '\n';
    case 't':  return '\t';
    case 'r':  return '\r';
    case '\\': return '\\';
    case '0':  return '\0';
    default:   return c;  /* 未知转义：保留转义后的原字符 */
    }
}

size_t unescape(const char *in, size_t n, char *out, size_t cap) {
    size_t k = 0, i = 0;
    while (i < n && k < cap) {
        if (in[i] == '\\') {
            if (i + 1 < n) {
                out[k++] = unescape_one(in[i + 1]);
                i += 2;
            } else {
                /* 末尾孤立反斜杠：后面没有字符可转义，安全丢弃。 */
                i++;
            }
        } else {
            out[k++] = in[i++];
        }
    }
    return k;
}
