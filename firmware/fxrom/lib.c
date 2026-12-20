// What GCC may call by itself in freestanding code (struct copies, clearing arrays).
#include <stddef.h>
void *memcpy(void *to, const void *from, size_t n) {
    unsigned char *t = to; const unsigned char *f = from;
    while (n--) *t++ = *f++;
    return to;
}
void *memset(void *to, int v, size_t n) {
    unsigned char *t = to;
    while (n--) *t++ = (unsigned char)v;
    return to;
}
