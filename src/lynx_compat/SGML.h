#ifndef SGML_H
#define SGML_H
#include <HTUtils.h>
#include <HTStream.h>

typedef enum {
    SGML_EMPTY,
    SGML_LITTERAL,
    SGML_CDATA,
    SGML_SCRIPT,
    SGML_RCDATA,
    SGML_MIXED,
    SGML_ELEMENT,
    SGML_PCDATA
} SGMLContent;

/* Compact C64 representation of Lynx's DTD structures. */
typedef struct {
    const char *name;
} attr;

typedef const attr *AttrList;

typedef unsigned char TagClass;

#define Tgc_INLINE 0x01
#define Tgc_PARA   0x02
#define Tgc_BLOCK  0x04
#define Tgc_LIST   0x08
#define Tgc_ITEM   0x10
#define Tgc_LINK   0x20
#define Tgc_ROW    0x40

typedef unsigned char TagFlags;
#define Tgf_endO   0x01
#define Tgf_startO 0x02
#define Tgf_mafse  0x04
#define Tgf_strict 0x08

typedef struct _tag HTTag;
struct _tag {
    const char *name;
    AttrList attributes;
    unsigned char number_of_attributes;
    unsigned char contents;
    TagClass tagclass;
    TagClass contains;
    TagClass contained;
    TagFlags flags;
};

typedef struct {
    const HTTag *tags;
    unsigned char number_of_tags;
} SGML_dtd;

typedef struct _HTStructured HTStructured;

typedef struct _HTStructuredClass {
    const char *name;
    void (*_free) (HTStructured *me);
    void (*_abort) (HTStructured *me, HTError e);
    void (*put_character) (HTStructured *me, int ch);
    void (*put_string) (HTStructured *me, const char *str);
    void (*put_block) (HTStructured *me, const char *str, int len);
    int (*start_element) (HTStructured *me, int element_number,
                          const BOOL *attribute_present,
                          STRING2PTR attribute_value,
                          int charset, char **include);
    int (*end_element) (HTStructured *me, int element_number,
                        char **include);
    int (*put_entity) (HTStructured *me, int entity_number);
} HTStructuredClass;

struct _HTStructured {
    const HTStructuredClass *isa;
};

extern const HTTag *SGMLFindTag(const SGML_dtd *dtd, const char *string);
extern HTStream *SGML_new(const SGML_dtd *dtd, HTStructured *target,
                          int extended_html);
extern const HTStreamClass SGMLParser;
#endif
