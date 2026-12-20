#ifndef HTCHUNK_H
#define HTCHUNK_H
#include <HTUtils.h>
#define LY_CHUNK_MAX 104
#define LY_ATTR_MAX  96
typedef struct _HTChunk {
    char data[LY_CHUNK_MAX];
    unsigned char size;
} HTChunk;
#define HTChunkInit(ch, grow) do { (ch)->size = 0; (ch)->data[0] = 0; } while (0)
#define HTChunkClear(ch) ((ch)->size = 0)
#define HTChunkPutc(ch, c) do { \
    if ((ch)->size < (unsigned char)(LY_CHUNK_MAX - 1)) \
        (ch)->data[(ch)->size++] = (char)(c); \
} while (0)
#define HTChunkPuts(ch, s) do { \
    const char *_hts = (s); \
    while (*_hts != 0) { HTChunkPutc((ch), *_hts); ++_hts; } \
} while (0)
#define HTChunkTerminate(ch) do { \
    if ((ch)->size < (unsigned char)LY_CHUNK_MAX) \
        (ch)->data[(ch)->size] = 0; \
} while (0)
#endif
