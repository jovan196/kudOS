#ifndef USER_UTILS_H
#define USER_UTILS_H

#include <stdint.h>
#include <stddef.h>

// Memory and string utility functions
void* memset(void *s, int c, size_t n);
void* memcpy(void* dest, const void* src, size_t n);
int memcmp(const void *s1, const void *s2, size_t n);
size_t strlen(const char* str);
int strcmp(const char* s1, const char* s2);
void print(const char* str);

#endif