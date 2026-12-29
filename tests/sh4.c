/* Linux SH-4 user-mode smoke test. No C library or firmware is needed. */
#include <stddef.h>

extern int test_all(void);

void *memset(void *dest, int value, size_t n) {
    unsigned char *p = dest;
    while (n--) *p++ = (unsigned char)value;
    return dest;
}

void *memcpy(void *dest, const void *src, size_t n) {
    unsigned char *p = dest;
    const unsigned char *q = src;
    while (n--) *p++ = *q++;
    return dest;
}

void _start(void) {
    int failed = test_all();
    register int code __asm__("r4") = failed ? 1 : 0;
    register int call __asm__("r3") = 1; /* exit */
    __asm__ volatile("trapa #0x11" : : "r"(call), "r"(code) : "t", "memory");
    for (;;) {}
}
