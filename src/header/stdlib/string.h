#ifndef _STRING_H
#define _STRING_H

#include <stdint.h>
#include <stddef.h>

/**
 * C standard memset, check man memset or
 * https://man7.org/linux/man-pages/man3/memset.3.html for more details
 * 
 * @param s Pointer to memory area to set
 * @param c Constant byte value for filling memory area
 * @param n Memory area size in byte 
 * 
 * @return Pointer s
*/
int strncmp(const char *s1, const char *s2, size_t n);
void* memset(void *s, int c, size_t n);

/**
 * C standard memcpy, check man memcpy or
 * https://man7.org/linux/man-pages/man3/memcpy.3.html for more details
 * 
 * @param dest Starting location for memory area to set
 * @param src Pointer to source memory
 * @param n Memory area size in byte 
 * 
 * @return Pointer dest
*/
void* memcpy(void* dest, const void* src, size_t n);

/**
 * C standard memcmp, check man memcmp or
 * https://man7.org/linux/man-pages/man3/memcmp.3.html for more details
 * 
 * @param s1 Pointer to first memory area
 * @param s2 Pointer to second memory area
 * @param n Memory area size in byte 
 * 
 * @return Integer as error code, zero for equality, non-zero for inequality
*/
int memcmp(const void *s1, const void *s2, size_t n);

/**
 * C standard memmove, check man memmove or
 * https://man7.org/linux/man-pages/man3/memmove.3.html for more details
 * 
 * @param dest Pointer to destination memory
 * @param src Pointer to source memory
 * @param n Memory area size in byte 
 * 
 * @return Pointer dest
*/
void *memmove(void *dest, const void *src, size_t n);

/**
 * Compare two strings
 * 
 * @param s1 Pointer to the first string
 * @param s2 Pointer to the second string
 * 
 * @return Integer less than, equal to, or greater than zero if s1 is found,
 *         respectively, to be less than, to match, or be greater than s2
*/
int strcmp(const char *s1, const char *s2);

/**
 * C standard strlen, returns the length of a string (excluding null terminator)
 * 
 * @param s Pointer to the null-terminated string to be measured
 * 
 * @return Number of bytes in the string pointed to by s
*/
size_t strlen(const char *s);

/**
 * Write formatted output to sized buffer
 *
 * @param str Pointer to a buffer where the resulting string is stored
 * @param size Maximum number of bytes to be used in the buffer
 * @param format String that contains format specifiers
 * @param ... Arguments to be formatted
 *
 * @return The number of characters that would have been written if size had been sufficiently large
 */
int snprintf(char *str, size_t size, const char *format, ...);

char *strcpy(char *dest, const char *src);
char *strncpy(char *dest, const char *src, size_t n);

#endif