/*
 * Compact DTD and HTML entity data for the Lynx64 port.
 *
 * Derived from Lynx's WWW/Library/Implementation/HTMLDTD.c, the generated
 * src0/src1_HTMLDTD.h tables and the entity data used by SGML.c.  The full
 * Lynx DTD carries two generations of 32-bit tag-class masks and several
 * megabytes of Unicode/chartrans tables; this C64 version keeps one sorted
 * table with the same parser contract (binary-searched tag/attribute names,
 * content models, omitted-end-tag flags) and a small entity map covering
 * the characters the 40-column PETSCII renderer can display.
 */
#include <HTUtils.h>
#include <HTMLDTD.h>
#include "util.h"

static const attr A_attr[] = {
    { "href" }
};
static const attr FORM_attr[] = {
    { "action" },
    { "method" }
};
static const attr INPUT_attr[] = {
    { "name" },
    { "type" },
    { "value" }
};
static const HTTag tags[] = {
    { "a", A_attr, 1, SGML_MIXED, Tgc_LINK, Tgc_INLINE, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, Tgf_endO },
    { "abbr", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "acronym", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "address", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "article", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "aside", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "b", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "base", NULL, 0, SGML_EMPTY, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "big", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "blockquote", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, Tgf_endO },
    { "body", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST, 0 },
    { "br", NULL, 0, SGML_EMPTY, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "button", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "caption", NULL, 0, SGML_MIXED, Tgc_ITEM, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_LIST, Tgf_endO },
    { "center", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "cite", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "code", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "col", NULL, 0, SGML_EMPTY, Tgc_INLINE, 0, Tgc_LIST, 0 },
    { "colgroup", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_INLINE, Tgc_LIST, Tgf_endO },
    { "dd", NULL, 0, SGML_MIXED, Tgc_ITEM, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_LIST, Tgf_endO },
    { "details", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "dfn", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "dir", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_ITEM, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "div", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "dl", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_ITEM, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "dt", NULL, 0, SGML_MIXED, Tgc_ITEM, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_LIST, Tgf_endO },
    { "em", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "fieldset", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "figcaption", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "figure", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "font", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "footer", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "form", FORM_attr, 2, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "h1", NULL, 0, SGML_MIXED, Tgc_PARA, Tgc_INLINE|Tgc_LINK, Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, Tgf_endO },
    { "h2", NULL, 0, SGML_MIXED, Tgc_PARA, Tgc_INLINE|Tgc_LINK, Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, Tgf_endO },
    { "h3", NULL, 0, SGML_MIXED, Tgc_PARA, Tgc_INLINE|Tgc_LINK, Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, Tgf_endO },
    { "h4", NULL, 0, SGML_MIXED, Tgc_PARA, Tgc_INLINE|Tgc_LINK, Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, Tgf_endO },
    { "h5", NULL, 0, SGML_MIXED, Tgc_PARA, Tgc_INLINE|Tgc_LINK, Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, Tgf_endO },
    { "h6", NULL, 0, SGML_MIXED, Tgc_PARA, Tgc_INLINE|Tgc_LINK, Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, Tgf_endO },
    { "head", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LINK, Tgc_BLOCK, Tgf_endO },
    { "header", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "hr", NULL, 0, SGML_EMPTY, Tgc_BLOCK, 0, Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "html", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, 0, 0 },
    { "i", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "img", NULL, 0, SGML_EMPTY, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "input", INPUT_attr, 3, SGML_EMPTY, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "kbd", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "label", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "legend", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "li", NULL, 0, SGML_MIXED, Tgc_ITEM, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_LIST, Tgf_endO },
    { "link", NULL, 0, SGML_EMPTY, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "listing", NULL, 0, SGML_LITTERAL, Tgc_BLOCK, 0, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "main", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "mark", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "menu", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_ITEM, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "meta", NULL, 0, SGML_EMPTY, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "nav", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "nobr", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "noscript", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "ol", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_ITEM, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "option", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "p", NULL, 0, SGML_MIXED, Tgc_PARA, Tgc_INLINE|Tgc_LINK, Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, Tgf_endO },
    { "pre", NULL, 0, SGML_MIXED, Tgc_PARA, Tgc_INLINE|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "q", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "s", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "samp", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "script", NULL, 0, SGML_LITTERAL, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "section", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "select", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "small", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "span", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "strike", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "strong", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "style", NULL, 0, SGML_LITTERAL, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "sub", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "summary", NULL, 0, SGML_MIXED, Tgc_BLOCK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "sup", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "table", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_LIST|Tgc_ITEM|Tgc_ROW, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "tbody", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_ROW, Tgc_LIST, Tgf_endO },
    { "td", NULL, 0, SGML_MIXED, Tgc_ITEM, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_ROW, Tgf_endO },
    { "textarea", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "tfoot", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_ROW, Tgc_LIST, Tgf_endO },
    { "th", NULL, 0, SGML_MIXED, Tgc_ITEM, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_LINK, Tgc_ROW, Tgf_endO },
    { "thead", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_ROW, Tgc_LIST, Tgf_endO },
    { "time", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "title", NULL, 0, SGML_RCDATA, Tgc_PARA, Tgc_INLINE, Tgc_PARA|Tgc_BLOCK, 0 },
    { "tr", NULL, 0, SGML_MIXED, Tgc_ROW, Tgc_ITEM, Tgc_LIST, Tgf_endO },
    { "tt", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "u", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "ul", NULL, 0, SGML_MIXED, Tgc_LIST, Tgc_ITEM, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 },
    { "var", NULL, 0, SGML_MIXED, Tgc_INLINE, Tgc_INLINE|Tgc_LINK, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "wbr", NULL, 0, SGML_EMPTY, Tgc_INLINE, 0, Tgc_INLINE|Tgc_PARA|Tgc_BLOCK|Tgc_LIST|Tgc_ITEM|Tgc_LINK, 0 },
    { "xmp", NULL, 0, SGML_LITTERAL, Tgc_BLOCK, 0, Tgc_BLOCK|Tgc_LIST|Tgc_ITEM, 0 }
};

const SGML_dtd HTML_dtd = {
    tags,
    (unsigned char)TABLESIZE(tags)
};

const HTTag HTTag_unrecognized = {
    NULL, NULL, 0, SGML_EMPTY, 0, 0, 0, 0
};

struct entity_entry {
    const char *name;
    const char *text;
};

static const struct entity_entry entities[] = {
    { "amp", "&" },
    { "apos", "'" },
    { "bull", "*" },
    { "copy", "(c)" },
    { "divide", "/" },
    { "emsp", " " },
    { "ensp", " " },
    { "gt", ">" },
    { "hellip", "..." },
    { "laquo", "<<" },
    { "ldquo", "\"" },
    { "lsquo", "'" },
    { "lt", "<" },
    { "mdash", "-" },
    { "middot", "*" },
    { "nbsp", " " },
    { "ndash", "-" },
    { "quot", "\"" },
    { "raquo", ">>" },
    { "rdquo", "\"" },
    { "reg", "(R)" },
    { "rsquo", "'" },
    { "shy", "" },
    { "thinsp", " " },
    { "times", "x" },
    { "trade", "(TM)" }
};

static unsigned char ent_name_eq(const char *a, const char *b)
{
    while (*a != 0 && *b != 0) {
        if (u_lower((unsigned char)*a) != u_lower((unsigned char)*b))
            return 0;
        ++a;
        ++b;
    }
    return (*a == 0 && *b == 0) ? 1 : 0;
}

const char *HTMLEntityText(const char *name)
{
    unsigned char i;
    for (i = 0; i < (unsigned char)TABLESIZE(entities); ++i) {
        if (ent_name_eq(entities[i].name, name))
            return entities[i].text;
    }
    return NULL;
}

const char *HTMLEntityNumeric(unsigned int code, char *scratch)
{
    if (code == 32 || code == 160 || code == 8194 || code == 8195 ||
        code == 8201)
        return " ";
    if (code >= 32 && code < 127) {
        scratch[0] = (char)u_ascii_to_petscii((unsigned char)code);
        scratch[1] = 0;
        return scratch;
    }
    switch (code) {
    case 169: return "(c)";
    case 171: return "<<";
    case 173: return "";
    case 174: return "(R)";
    case 187: return ">>";
    case 215: return "x";
    case 247: return "/";
    case 8211:
    case 8212: return "-";
    case 8216:
    case 8217: return "'";
    case 8220:
    case 8221: return "\"";
    case 8226: return "*";
    case 8230: return "...";
    case 8482: return "(TM)";
    default: return NULL;
    }
}
