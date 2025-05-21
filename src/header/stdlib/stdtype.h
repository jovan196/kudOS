#ifndef _STDTYPE_H
#define _STDTYPE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef uint8_t  byte;
typedef uint32_t uint32;
typedef uint16_t uint16;
typedef uint8_t  uint8;

#if !defined(__cplusplus) && !defined(__bool_true_false_are_defined)
#ifndef bool
typedef enum { false = 0, true = 1 } bool;
#endif
#endif

#endif // _STDTYPE_H