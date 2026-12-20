#ifndef HTSTREAM_H
#define HTSTREAM_H
#include <HTUtils.h>
typedef struct _HTStream HTStream;
typedef struct _HTStreamClass {
    const char *name;
    void (*_free) (HTStream *me);
    void (*_abort) (HTStream *me, HTError e);
    void (*put_character) (HTStream *me, int ch);
    void (*put_string) (HTStream *me, const char *str);
    void (*put_block) (HTStream *me, const char *str, int len);
} HTStreamClass;
#ifndef HTSTREAM_INTERNAL
struct _HTStream {
    const HTStreamClass *isa;
};
#endif
#endif
