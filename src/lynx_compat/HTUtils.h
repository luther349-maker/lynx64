#ifndef HTUTILS_H
#define HTUTILS_H
#include <stddef.h>
typedef unsigned char BOOL;
typedef BOOL BOOLEAN;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#ifndef YES
#define YES 1
#define NO 0
#endif
#ifndef NULL
#define NULL ((void *)0)
#endif
typedef int HTError;
#define GCC_UNUSED
#define UCH(ch) ((unsigned char)(ch))
#define TOASCII(c) (c)
#define FROMASCII(c) (c)
#define WHITE(c) ((UCH(c) == ' ') || (UCH(c) == '\t') || \
                  (UCH(c) == '\n') || (UCH(c) == '\r') || \
                  (UCH(c) == '\f') || (UCH(c) == '\v'))
#define STRING2PTR const char * const *
#define TABLESIZE(v) (sizeof(v) / sizeof(v[0]))
#define FREE(x) do { (x) = NULL; } while (0)
#endif
