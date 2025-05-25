#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include "header/stdlib/string.h"

void* memset(void *s, int c, size_t n) {
    uint8_t *buf = (uint8_t*) s;
    for (size_t i = 0; i < n; i++)
        buf[i] = (uint8_t) c;
    return s;
}

void* memcpy(void* restrict dest, const void* restrict src, size_t n) {
    uint8_t *dstbuf       = (uint8_t*) dest;
    const uint8_t *srcbuf = (const uint8_t*) src;
    for (size_t i = 0; i < n; i++)
        dstbuf[i] = srcbuf[i];
    return dstbuf;
}

int memcmp(const void *s1, const void *s2, size_t n) {
    const uint8_t *buf1 = (const uint8_t*) s1;
    const uint8_t *buf2 = (const uint8_t*) s2;
    for (size_t i = 0; i < n; i++) {
        if (buf1[i] < buf2[i])
            return -1;
        else if (buf1[i] > buf2[i])
            return 1;
    }

    return 0;
}

void *memmove(void *dest, const void *src, size_t n) {
    uint8_t *dstbuf       = (uint8_t*) dest;
    const uint8_t *srcbuf = (const uint8_t*) src;
    if (dstbuf < srcbuf) {
        for (size_t i = 0; i < n; i++)
            dstbuf[i]   = srcbuf[i];
    } else {
        for (size_t i = n; i != 0; i--)
            dstbuf[i-1] = srcbuf[i-1];
    }    return dest;
}

int strcmp(const char *s1, const char *s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return (unsigned char)*s1 - (unsigned char)*s2;
}

size_t strlen(const char *s) {
    size_t len = 0;
    while (s[len] != '\0') {
        len++;
    }
    return len;
}

char *strcpy(char *dest, const char *src) {
    char *p = dest;
    while ((*p++ = *src++));
    return dest;
}

char *strncpy(char *dest, const char *src, size_t n) {
    char *p = dest;
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++) {
        p[i] = src[i];
    }
    for (; i < n; i++) {
        p[i] = '\0';
    }
    return dest;
}

// Format and write a string to the given buffer with size constraint
int snprintf(char *str, size_t size, const char *format, ...) {
    va_list args;
    va_start(args, format);
    
    if (size == 0) {
        va_end(args);
        return 0;
    }
    
    // Reserve space for null terminator
    size_t remaining = size - 1;
    size_t written = 0;
    char *dest = str;
    
    // Process format string character by character
    for (const char *p = format; *p && remaining > 0; p++) {
        if (*p == '%') {
            p++;
            if (*p == 'd') {
                // Integer formatting
                int num = va_arg(args, int);
                
                char buf[16];
                int i = 0;
                
                if (num == 0) {
                    if (remaining > 0) {
                        *dest++ = '0';
                        written++;
                        remaining--;
                    }
                    continue;
                }
                
                if (num < 0) {
                    if (remaining > 0) {
                        *dest++ = '-';
                        written++;
                        remaining--;
                    }
                    num = -num;
                }
                
                // Convert number to string (reversed)
                while (num > 0 && i < 15) {
                    buf[i++] = '0' + (num % 10);
                    num /= 10;
                }
                
                // Write digits in correct order
                while (i > 0 && remaining > 0) {
                    *dest++ = buf[--i];
                    written++;
                    remaining--;
                }
            } else if (*p == 's') {
                // String formatting
                const char *s = va_arg(args, const char*);
                
                while (s && *s && remaining > 0) {
                    *dest++ = *s++;
                    written++;
                    remaining--;
                }
            } else if (*p == '%') {
                // Literal % character
                if (remaining > 0) {
                    *dest++ = '%';
                    written++;
                    remaining--;
                }
            }
        } else {
            // Regular character
            *dest++ = *p;
            written++;
            remaining--;
        }
    }
    
    // Null-terminate the output string
    *dest = '\0';
    
    va_end(args);
    return written;
}