/*
 * Trimmed Lynx SGML/HTML parser for the Commodore 64 port.
 *
 * Derived from Lynx's WWW/Library/Implementation/SGML.c (state machine,
 * DTD binary-searched tag lookup, attribute/entity handling and element
 * stack recovery), with the HTML-element tables reduced to HTMLDTD.c.
 * Removed for the stock 64 KB target: CJK/EUC/SJIS conversion, Unicode
 * character-set translation, pretty-source/trace output, SELECT/OBJECT
 * alternates, forms-only state, dynamic HTChunk allocation, marked-section
 * includes, CSI/cookie hacks and heap-based element stack overflow.
 *
 * The parser keeps the Lynx stream callback contract:
 *   start_element / end_element / put_character / put_string / put_block
 * and runs entirely from static storage.
 */
#define HTSTREAM_INTERNAL 1

#include <HTUtils.h>
#include <HTStream.h>
#include <HTMLDTD.h>
#include <SGML.h>
#include "util.h"

#define MAX_PARSER_DEPTH 12
#define MAX_PARSER_ATTRS 3
#define PARSER_BUF_MAX  96

typedef enum {
    S_text = 0,
    S_tag,
    S_end,
    S_tag_gap,
    S_attr,
    S_attr_gap,
    S_equals,
    S_value,
    S_squoted,
    S_dquoted,
    S_ero,
    S_entity,
    S_cro,
    S_incro,
    S_exclamation,
    S_comment,
    S_doctype,
    S_pi,
    S_junk_tag,
    S_litteral
} sgml_state;

struct _HTStream {
    const HTStreamClass *isa;
    const SGML_dtd *dtd;
    const HTStructuredClass *actions;
    HTStructured *target;
    const HTTag *current_tag;
    const HTTag *unknown_tag;
    const HTTag *stack[MAX_PARSER_DEPTH];
    const HTTag *overflow;
    BOOL present[MAX_PARSER_ATTRS];
    const char *value_ptrs[MAX_PARSER_ATTRS];
    unsigned char size;
    unsigned char depth;
    unsigned char state;
    unsigned char current_attr;
    unsigned char is_hex;
    unsigned char excl_dashes;
    unsigned char comment_dashes;
    unsigned char decl_quote;
    unsigned char decl_bracket;
};

static struct _HTStream sgml_stream;
static char sgml_value_buf[MAX_PARSER_ATTRS][PARSER_BUF_MAX];
static char sgml_buf[PARSER_BUF_MAX];
static HTStream *sw_me;
static const char *sw_p;
static const char *sw_end;
static const char *sw_start;
static const char *ft_p;
static const HTTag *ft_last_tag;
static char ft_last_name[11];

static void parser_start_element(HTStream *me);
static void parser_end_element(HTStream *me, const HTTag *old_tag);
static void parser_pop_element(HTStream *me);
static void sgml_character(HTStream *me, int c_in);

static unsigned char name_start(unsigned char c)
{
    return (unsigned char)u_isalpha(c);
}

static unsigned char name_char(unsigned char c)
{
    if (u_isalnum(c))
        return 1;
    return (c == '_' || c == '-' || c == '.' || c == ':') ? 1 : 0;
}

static int case_comp(const char *a, const char *b)
{
    unsigned char ca, cb;
    while (*a != 0 && *b != 0) {
        ca = (unsigned char)*a;
        cb = (unsigned char)*b;
        if (ca >= 'A' && ca <= 'Z')
            ca &= 0x7F;
        if (cb >= 'A' && cb <= 'Z')
            cb &= 0x7F;
        if (ca != cb)
            return (int)ca - (int)cb;
        ++a;
        ++b;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

/* Binary search in the sorted DTD tag table, as in Lynx SGMLFindTag(). */
const HTTag *SGMLFindTag(const SGML_dtd *dtd, const char *s)
{
    int low, high, mid, diff;

    if (s == NULL || *s == 0)
        return NULL;
    low = 0;
    high = (int)dtd->number_of_tags;
    while (low < high) {
        mid = low + ((high - low) / 2);
        diff = case_comp(dtd->tags[mid].name, s);
        if (diff == 0)
            return &dtd->tags[mid];
        if (diff < 0)
            low = mid + 1;
        else
            high = mid;
    }
    if (name_start((unsigned char)*s))
        return &HTTag_unrecognized;
    return NULL;
}

static unsigned char element_valid_within(const HTTag *new_tag,
                                          const HTTag *stacked_tag)
{
    if (stacked_tag == NULL || new_tag == NULL)
        return 1;
    if ((new_tag->tagclass & stacked_tag->contains) != 0 &&
        (stacked_tag->tagclass & new_tag->contained) != 0)
        return 1;
    return 0;
}

/* A stacked element may be implicitly closed before a new start tag. */
static unsigned char can_close(const HTTag *new_tag, const HTTag *stacked_tag)
{
    if (stacked_tag == NULL)
        return 0;
    if ((stacked_tag->flags & Tgf_endO) != 0)
        return 1;
    if (stacked_tag->tagclass == Tgc_INLINE && new_tag != NULL &&
        new_tag->tagclass != Tgc_INLINE && new_tag->tagclass != Tgc_LINK)
        return 1;
    return 0;
}

static const HTTag *parser_top(HTStream *me)
{
    if (me->overflow != NULL)
        return me->overflow;
    if (me->depth > 0)
        return me->stack[me->depth - 1];
    return NULL;
}

static void parser_pop_element(HTStream *me)
{
    const HTTag *tag;
    char *include;

    if (me->overflow != NULL) {
        tag = me->overflow;
        me->overflow = NULL;
    } else if (me->depth > 0) {
        --me->depth;
        tag = me->stack[me->depth];
    } else {
        return;
    }
    include = NULL;
    (*me->actions->end_element)(me->target,
                                (int)(tag - me->dtd->tags),
                                &include);
}

/* Pop any open elements above the matching end tag, as Lynx's stack
 * recovery does for omitted optional end tags and misnested inline tags.
 */
static void parser_end_element(HTStream *me, const HTTag *old_tag)
{
    int i;

    if (old_tag == NULL || old_tag == me->unknown_tag ||
        old_tag->name == NULL || old_tag->contents == SGML_EMPTY)
        return;

    if (old_tag == me->overflow) {
        parser_pop_element(me);
        return;
    }

    for (i = (int)me->depth - 1; i >= 0; --i) {
        if (me->stack[i] == old_tag) {
            while (me->overflow != NULL || (int)me->depth - 1 > i)
                parser_pop_element(me);
            parser_pop_element(me);
            return;
        }
    }

    /* An unmatched end tag may still terminate optional open elements. */
    while (parser_top(me) != NULL &&
           (parser_top(me)->flags & Tgf_endO) != 0)
        parser_pop_element(me);
}

static void parser_start_element(HTStream *me)
{
    const HTTag *new_tag = me->current_tag;
    const HTTag *top;
    int i;
    char *include;

    if (new_tag == NULL || new_tag == me->unknown_tag ||
        new_tag->name == NULL)
        return;

    while ((top = parser_top(me)) != NULL) {
        if (element_valid_within(new_tag, top))
            break;
        if (!can_close(new_tag, top))
            break;
        parser_pop_element(me);
    }

    for (i = 0; i < MAX_PARSER_ATTRS; ++i)
        me->value_ptrs[i] = sgml_value_buf[i];

    if (new_tag->contents != SGML_EMPTY &&
        me->depth >= MAX_PARSER_DEPTH && me->overflow != NULL)
        parser_pop_element(me);

    include = NULL;
    (*me->actions->start_element)(me->target,
                                  (int)(new_tag - me->dtd->tags),
                                  me->present,
                                  (STRING2PTR) me->value_ptrs,
                                  0, &include);

    if (new_tag->contents != SGML_EMPTY) {
        if (me->depth < MAX_PARSER_DEPTH) {
            me->stack[me->depth] = new_tag;
            ++me->depth;
        } else {
            me->overflow = new_tag;
        }
    }
}

static void buf_put(HTStream *me, unsigned char c)
{
    if (me->size < (unsigned char)(PARSER_BUF_MAX - 1))
        sgml_buf[me->size++] = (char)c;
}

static void buf_term(HTStream *me)
{
    sgml_buf[me->size] = 0;
}

static void parser_putc(HTStream *me, unsigned char c)
{
    (*me->actions->put_character)(me->target, (int)c);
}

static void parser_puts(HTStream *me, const char *s)
{
    (*me->actions->put_string)(me->target, s);
}

static void parser_attribute_name(HTStream *me, const char *s)
{
    const HTTag *tag = me->current_tag;
    int low, high, mid, diff;

    if (tag == NULL || tag == me->unknown_tag ||
        tag->attributes == NULL) {
        me->current_attr = 0xFF;
        return;
    }
    low = 0;
    high = (int)tag->number_of_attributes;
    while (low < high) {
        mid = low + ((high - low) / 2);
        diff = case_comp(tag->attributes[mid].name, s);
        if (diff == 0) {
            if (mid < MAX_PARSER_ATTRS) {
                me->present[mid] = TRUE;
                sgml_value_buf[mid][0] = 0;
                me->current_attr = (unsigned char)mid;
            } else {
                me->current_attr = 0xFF;
            }
            return;
        }
        if (diff < 0)
            low = mid + 1;
        else
            high = mid;
    }
    me->current_attr = 0xFF;
}

static void parser_attribute_value(HTStream *me, const char *s)
{
    unsigned char i;

    if (me->current_attr != 0xFF &&
        me->current_attr < MAX_PARSER_ATTRS) {
        i = 0;
        while (s[i] != 0 && i < (unsigned char)(PARSER_BUF_MAX - 1)) {
            unsigned char c = (unsigned char)s[i];
            if (c == '\012' || c == '\015' || c == '\t')
                c = ' ';
            sgml_value_buf[me->current_attr][i++] = (char)c;
        }
        sgml_value_buf[me->current_attr][i] = 0;
    }
    me->current_attr = 0xFF;
}

static unsigned char hex_value(unsigned char c)
{
    c = u_lower(c);
    if (c >= '0' && c <= '9')
        return (unsigned char)(c - '0');
    if (c >= 'a' && c <= 'f')
        return (unsigned char)(c - 'a' + 10);
    return 0xFF;
}

/* Return 0 = mismatch/recover, 1 = still possible, 2 = full close tag.
 * Matches "</name>" with optional whitespace after "<", after "/" and
 * before ">", as Lynx's S_litteral recovery does.
 */
static unsigned char literal_match(HTStream *me, const HTTag *tag)
{
    const char *name;
    unsigned char n, i, idx;

    if (me->size == 0 || tag == NULL || tag->name == NULL)
        return 0;
    i = 0;
    while (i < me->size && u_isspace((unsigned char)sgml_buf[i]))
        ++i;
    if (i == me->size)
        return 1;
    if (sgml_buf[i] != '/')
        return 0;
    ++i;
    while (i < me->size && u_isspace((unsigned char)sgml_buf[i]))
        ++i;
    if (i == me->size)
        return 1;
    name = tag->name;
    n = u_strlen(name);
    for (idx = 0; idx < n; ++idx) {
        if (i == me->size)
            return 1;
        if (u_lower((unsigned char)sgml_buf[i]) !=
            u_lower((unsigned char)name[idx]))
            return 0;
        ++i;
    }
    if (i == me->size)
        return 1;
    if (sgml_buf[i] == '>')
        return (i + 1 == me->size) ? 2 : 0;
    if (!u_isspace((unsigned char)sgml_buf[i]))
        return 0;
    while (i < me->size && u_isspace((unsigned char)sgml_buf[i]))
        ++i;
    if (i == me->size)
        return 1;
    if (sgml_buf[i] == '>')
        return (i + 1 == me->size) ? 2 : 0;
    return 0;
}

/* Handle a named or numeric entity using the compact DTD entity map. */
static void parser_entity(HTStream *me, unsigned char c, unsigned char *redo)
{
    const char *text;

    buf_term(me);
    text = HTMLEntityText(sgml_buf);
    if (text != NULL)
        parser_puts(me, text);
    else {
        parser_putc(me, '&');
        parser_puts(me, sgml_buf);
    }
    me->size = 0;
    me->state = S_text;
    if (text == NULL || c != ';')
        *redo = 1;
}

static void parser_number(HTStream *me, unsigned char c, unsigned char *redo)
{
    const char *text;
    char scratch[4];
    unsigned int code;
    unsigned char i, d;

    buf_term(me);
    code = 0;
    for (i = 0; sgml_buf[i] != 0; ++i) {
        if (me->is_hex) {
            d = hex_value((unsigned char)sgml_buf[i]);
            if (code <= 0x0FFFU)
                code = (unsigned int)((code << 4) | d);
            else
                code = 0xFFFFU;
        } else {
            d = (unsigned char)(sgml_buf[i] - '0');
            if (code <= 6553U)
                code = (unsigned int)(code * 10U + d);
            else
                code = 0xFFFFU;
        }
    }
    text = HTMLEntityNumeric(code, scratch);
    if (text != NULL) {
        parser_puts(me, text);
        if (c != ';')
            *redo = 1;
    } else {
        parser_puts(me, me->is_hex ? "&#x" : "&#");
        parser_puts(me, sgml_buf);
        *redo = 1;
    }
    me->size = 0;
    me->is_hex = 0;
    me->state = S_text;
}

static void sgml_character(HTStream *me, int c_in)
{
    unsigned char c = (unsigned char)c_in;
    unsigned char redo;
    unsigned char guard;
    unsigned char i, res;
    const HTTag *tag;
    const HTTag *top;

    redo = 1;
    guard = 0;
    while (redo) {
        redo = 0;
        if (++guard > 8)
            return;

        /* Lynx ignores C0 controls except tab/LF/CR, and DEL. */
        if (c < 32 && c != '\t' && c != '\n' && c != '\r' &&
            c != '\f' && c != '\v')
            return;
        if (c == 127)
            return;

        switch (me->state) {
        case S_text:
            top = parser_top(me);
            if (top != NULL && top->contents == SGML_LITTERAL && c == '<') {
                me->size = 0;
                me->state = S_litteral;
                break;
            }
            if (c == '&' &&
                (top == NULL || top->contents == SGML_MIXED ||
                 top->contents == SGML_ELEMENT ||
                 top->contents == SGML_PCDATA ||
                 top->contents == SGML_RCDATA)) {
                me->size = 0;
                me->state = S_ero;
                break;
            }
            if (c == '<') {
                me->size = 0;
                me->state = S_tag;
                break;
            }
            parser_putc(me, c);
            break;

        case S_tag:
            if (me->size == 0 && c == '!') {
                me->excl_dashes = 0;
                me->state = S_exclamation;
                break;
            }
            if (me->size == 0 && c == '?') {
                me->state = S_pi;
                break;
            }
            if (me->size == 0 && c == '/') {
                me->state = S_end;
                break;
            }
            if (me->size == 0) {
                if (name_start(c)) {
                    buf_put(me, c);
                    break;
                }
                /* '<' was not the start of a tag: recover it as text. */
                parser_putc(me, '<');
                me->state = S_text;
                redo = 1;
                break;
            }
            if (name_char(c)) {
                buf_put(me, c);
                break;
            }
            buf_term(me);
            tag = SGMLFindTag(me->dtd, sgml_buf);
            me->size = 0;
            if (tag == NULL) {
                me->state = S_junk_tag;
                break;
            }
            me->current_tag = tag;
            me->current_attr = 0xFF;
            for (i = 0; i < MAX_PARSER_ATTRS; ++i) {
                me->present[i] = FALSE;
                sgml_value_buf[i][0] = 0;
            }
            if (c == '>') {
                parser_start_element(me);
                me->state = S_text;
            } else if (c == '<') {
                parser_start_element(me);
                me->state = S_tag;
            } else {
                /* whitespace or XML self-closing slash */
                me->state = S_tag_gap;
            }
            break;

        case S_tag_gap:
            if (u_isspace(c) || c == '/')
                break;
            if (c == '>') {
                parser_start_element(me);
                me->state = S_text;
                break;
            }
            me->size = 0;
            buf_put(me, c);
            me->state = S_attr;
            break;

        case S_attr:
            if (u_isspace(c) || c == '=' || c == '>') {
                if (c == '>' && me->size > 0 &&
                    sgml_buf[me->size - 1] == '/')
                    --me->size;
                buf_term(me);
                if (me->size > 0)
                    parser_attribute_name(me, sgml_buf);
                me->size = 0;
                if (c == '>') {
                    parser_start_element(me);
                    me->state = S_text;
                } else if (c == '=') {
                    me->state = S_equals;
                } else {
                    me->state = S_attr_gap;
                }
            } else {
                buf_put(me, c);
            }
            break;

        case S_attr_gap:
            if (u_isspace(c) || c == '/')
                break;
            if (c == '>') {
                parser_start_element(me);
                me->state = S_text;
                break;
            }
            if (c == '=') {
                me->state = S_equals;
                break;
            }
            me->size = 0;
            buf_put(me, c);
            me->state = S_attr;
            break;

        case S_equals:
            if (u_isspace(c))
                break;
            if (c == '>') {
                parser_start_element(me);
                me->state = S_text;
                break;
            }
            me->size = 0;
            if (c == '\'') {
                me->state = S_squoted;
            } else if (c == '"') {
                me->state = S_dquoted;
            } else {
                me->state = S_value;
                redo = 1;
            }
            break;

        case S_value:
            if (u_isspace(c) || c == '>') {
                buf_term(me);
                parser_attribute_value(me, sgml_buf);
                me->size = 0;
                if (c == '>') {
                    parser_start_element(me);
                    me->state = S_text;
                } else {
                    me->state = S_tag_gap;
                }
            } else {
                buf_put(me, c);
            }
            break;

        case S_squoted:
            if (c == '\'') {
                buf_term(me);
                parser_attribute_value(me, sgml_buf);
                me->size = 0;
                me->state = S_tag_gap;
            } else {
                buf_put(me, c);
            }
            break;

        case S_dquoted:
            if (c == '"') {
                buf_term(me);
                parser_attribute_value(me, sgml_buf);
                me->size = 0;
                me->state = S_tag_gap;
            } else {
                buf_put(me, c);
            }
            break;

        case S_end:
            if (me->size == 0 ? name_start(c) : name_char(c)) {
                buf_put(me, c);
                break;
            }
            buf_term(me);
            if (me->size == 0) {
                tag = parser_top(me);
            } else {
                tag = SGMLFindTag(me->dtd, sgml_buf);
            }
            me->size = 0;
            if (tag != NULL && tag != me->unknown_tag)
                parser_end_element(me, tag);
            me->current_tag = NULL;
            me->state = (c == '>') ? S_text : S_junk_tag;
            break;

        case S_ero:
            if (c == '#') {
                me->state = S_cro;
                break;
            }
            me->state = S_entity;
            redo = 1;
            break;

        case S_entity:
            if (me->size == 0 ? name_start(c) : name_char(c)) {
                buf_put(me, c);
                break;
            }
            if (me->size == 0) {
                parser_putc(me, '&');
                me->state = S_text;
                redo = 1;
                break;
            }
            parser_entity(me, c, &redo);
            break;

        case S_cro:
            if (u_lower(c) == 'x') {
                me->is_hex = 1;
                me->state = S_incro;
                break;
            }
            if (u_isdigit(c)) {
                me->is_hex = 0;
                me->size = 0;
                buf_put(me, c);
                me->state = S_incro;
                break;
            }
            parser_puts(me, "&#");
            me->state = S_text;
            redo = 1;
            break;

        case S_incro:
            if (me->is_hex ? (hex_value(c) != 0xFF) : u_isdigit(c)) {
                buf_put(me, c);
                break;
            }
            if (me->size == 0) {
                parser_puts(me, me->is_hex ? "&#x" : "&#");
                me->is_hex = 0;
                me->state = S_text;
                redo = 1;
                break;
            }
            parser_number(me, c, &redo);
            break;

        case S_exclamation:
            if (c == '-') {
                if (me->excl_dashes != 0) {
                    me->excl_dashes = 0;
                    me->comment_dashes = 0;
                    me->state = S_comment;
                } else {
                    me->excl_dashes = 1;
                }
                break;
            }
            if (me->excl_dashes != 0)
                me->excl_dashes = 0;
            if (c == '>') {
                me->state = S_text;
                break;
            }
            me->decl_quote = 0;
            me->decl_bracket = 0;
            me->state = S_doctype;
            redo = 1;
            break;

        case S_comment:
            if (c == '-') {
                if (me->comment_dashes < 3)
                    ++me->comment_dashes;
            } else if (c == '>' && me->comment_dashes >= 2) {
                me->comment_dashes = 0;
                me->state = S_text;
            } else {
                me->comment_dashes = 0;
            }
            break;

        case S_doctype:
            if (me->decl_quote != 0) {
                if (c == me->decl_quote)
                    me->decl_quote = 0;
                break;
            }
            if (c == '"' || c == '\'') {
                me->decl_quote = c;
                break;
            }
            if (c == '[') {
                ++me->decl_bracket;
                break;
            }
            if (c == ']' && me->decl_bracket != 0) {
                --me->decl_bracket;
                break;
            }
            if (c == '>' && me->decl_bracket == 0)
                me->state = S_text;
            break;

        case S_pi:
            if (c == '>')
                me->state = S_text;
            break;

        case S_junk_tag:
            if (c == '>')
                me->state = S_text;
            break;

        case S_litteral:
            top = parser_top(me);
            buf_put(me, c);
            res = literal_match(me, top);
            if (res == 2) {
                me->size = 0;
                me->state = S_text;
                parser_pop_element(me);
            } else if (res == 0) {
                parser_putc(me, '<');
                for (i = 0; i + 1 < me->size; ++i)
                    parser_putc(me, (unsigned char)sgml_buf[i]);
                me->size = 0;
                me->state = S_text;
                redo = 1;
            } else if (me->size >= (unsigned char)(PARSER_BUF_MAX - 1)) {
                parser_putc(me, '<');
                for (i = 0; i < me->size; ++i)
                    parser_putc(me, (unsigned char)sgml_buf[i]);
                me->size = 0;
                me->state = S_text;
            }
            break;

        default:
            me->state = S_text;
            break;
        }
    }
}

static void SGML_character(HTStream *me, int c_in)
{
    sgml_character(me, c_in);
}

static unsigned char ft_alpha(unsigned char c)
{
    return ((c >= 0x41 && c <= 0x5A) || (c >= 0xC1 && c <= 0xDA)) ? 1 : 0;
}

static unsigned char ft_namechar(unsigned char c)
{
    if (ft_alpha(c) || (c >= 0x30 && c <= 0x39))
        return 1;
    return (c == 0xA4 || c == 0x2D || c == 0x2E || c == 0x3A) ? 1 : 0;
}

/* Fast path for ordinary attributes on a start tag. Falls back to the
 * character state machine on anything unusual or split across chunks. */
static unsigned char fast_attrs(void)
{
    char *b;
    unsigned char c, q;

    while (ft_p < sw_end) {
        while (ft_p < sw_end && u_isspace((unsigned char)*ft_p))
            ++ft_p;
        if (ft_p >= sw_end)
            return 0;
        c = (unsigned char)*ft_p;
        if (c == '>')
            return 1;
        if (c == '/' || c == '=' || c == '<')
            return 0;
        b = sgml_buf;
        while (ft_p < sw_end) {
            c = (unsigned char)*ft_p;
            if (u_isspace(c) || c == '=' || c == '>')
                break;
            if (c == '/' || c == '<')
                return 0;
            if (b >= sgml_buf + PARSER_BUF_MAX - 1)
                return 0;
            *b++ = (char)c;
            ++ft_p;
        }
        if (b == sgml_buf || ft_p >= sw_end)
            return 0;
        *b = 0;
        parser_attribute_name(sw_me, sgml_buf);
        while (ft_p < sw_end && u_isspace((unsigned char)*ft_p))
            ++ft_p;
        if (ft_p >= sw_end)
            return 0;
        if (*ft_p == '=') {
            ++ft_p;
            while (ft_p < sw_end && u_isspace((unsigned char)*ft_p))
                ++ft_p;
            if (ft_p >= sw_end)
                return 0;
            c = (unsigned char)*ft_p;
            q = 0;
            if (c == '"' || c == '\'') {
                q = c;
                ++ft_p;
            }
            b = sgml_buf;
            while (ft_p < sw_end) {
                c = (unsigned char)*ft_p;
                if (q != 0) {
                    if (c == q) {
                        ++ft_p;
                        break;
                    }
                } else if (u_isspace(c) || c == '>') {
                    break;
                }
                if (b < sgml_buf + PARSER_BUF_MAX - 1)
                    *b++ = (char)c;
                ++ft_p;
            }
            if (ft_p >= sw_end)
                return 0;
            *b = 0;
            parser_attribute_value(sw_me, sgml_buf);
        }
    }
    return 0;
}

static unsigned char fast_tag(void)
{
    const HTTag *top;
    const HTTag *tag;
    char *b;
    unsigned char c, endtag;

    ft_p = sw_p + 1;
    if (ft_p + 1 >= sw_end)
        return 0;
    top = parser_top(sw_me);
    if (top != NULL && top->contents == SGML_LITTERAL)
        return 0;
    c = (unsigned char)*ft_p;
    endtag = 0;
    if (c == '/') {
        endtag = 1;
        ++ft_p;
        if (ft_p >= sw_end)
            return 0;
        c = (unsigned char)*ft_p;
    }
    if (!ft_alpha(c))
        return 0;
    b = sgml_buf;
    *b++ = (char)c;
    ++ft_p;
    while (ft_p < sw_end) {
        c = (unsigned char)*ft_p;
        if (!ft_namechar(c))
            break;
        if (b >= sgml_buf + PARSER_BUF_MAX - 1)
            return 0;
        *b++ = (char)c;
        ++ft_p;
    }
    if (ft_p >= sw_end)
        return 0;
    c = (unsigned char)*ft_p;
    if (c != '>' && (endtag || !u_isspace(c)))
        return 0;
    *b = 0;
    if (endtag) {
        if (top != NULL && top != sw_me->unknown_tag &&
            top->name != NULL &&
            case_comp(top->name, sgml_buf) == 0)
            tag = top;
        else
            tag = SGMLFindTag(sw_me->dtd, sgml_buf);
    } else if (ft_last_tag != NULL &&
               case_comp(ft_last_name, sgml_buf) == 0) {
        tag = ft_last_tag;
    } else {
        tag = SGMLFindTag(sw_me->dtd, sgml_buf);
        if (tag != NULL) {
            ft_last_tag = tag;
            u_strcpy(ft_last_name, sgml_buf, sizeof(ft_last_name));
        }
    }
    sw_me->size = 0;
    if (endtag) {
        if (tag != NULL && tag != sw_me->unknown_tag)
            parser_end_element(sw_me, tag);
        sw_me->current_tag = NULL;
    } else {
        if (tag == NULL)
            return 0;
        sw_me->current_tag = tag;
        sw_me->current_attr = 0xFF;
        sw_me->present[0] = FALSE;
        sw_me->present[1] = FALSE;
        sw_me->present[2] = FALSE;
        sgml_value_buf[0][0] = 0;
        sgml_value_buf[1][0] = 0;
        sgml_value_buf[2][0] = 0;
        if (*ft_p != '>') {
            if (!fast_attrs())
                return 0;
        }
        parser_start_element(sw_me);
    }
    sw_me->state = S_text;
    sw_p = ft_p + 1;
    return 1;
}

static void SGML_write(HTStream *me, const char *str, int l)
{
    unsigned char c;

    sw_me = me;
    sw_p = str;
    sw_end = str + l;
    while (sw_p < sw_end) {
        if (me->state == S_text) {
            if (*sw_p == '<' && fast_tag())
                continue;
            sw_start = sw_p;
            while (sw_p < sw_end) {
                c = (unsigned char)*sw_p;
                if (c < 0x20 || c == 127 || c == '<' || c == '&')
                    break;
                ++sw_p;
            }
            if (sw_p > sw_start) {
                (*me->actions->put_block)(me->target, sw_start,
                                          (int)(sw_p - sw_start));
                continue;
            }
        }
        sgml_character(me, (unsigned char)*sw_p);
        ++sw_p;
    }
}

static void SGML_string(HTStream *me, const char *str)
{
    while (*str != 0) {
        sgml_character(me, (unsigned char)*str);
        ++str;
    }
}

/* Flush unterminated text constructs at EOF instead of dropping bytes. */
static void parser_flush_pending(HTStream *me)
{
    buf_term(me);
    switch (me->state) {
    case S_ero:
        parser_putc(me, '&');
        break;
    case S_entity:
        parser_putc(me, '&');
        parser_puts(me, sgml_buf);
        break;
    case S_cro:
        parser_puts(me, "&#");
        break;
    case S_incro:
        parser_puts(me, me->is_hex ? "&#x" : "&#");
        parser_puts(me, sgml_buf);
        break;
    case S_tag:
        parser_putc(me, '<');
        parser_puts(me, sgml_buf);
        break;
    case S_end:
        parser_puts(me, "</");
        parser_puts(me, sgml_buf);
        break;
    case S_litteral:
        parser_putc(me, '<');
        parser_puts(me, sgml_buf);
        break;
    default:
        break;
    }
    me->size = 0;
}

static void SGML_free(HTStream *me)
{
    parser_flush_pending(me);
    while (parser_top(me) != NULL)
        parser_pop_element(me);
    if (me->actions != NULL && me->actions->_free != NULL)
        (*me->actions->_free)(me->target);
    me->size = 0;
    me->state = S_text;
}

static void SGML_abort(HTStream *me, HTError e)
{
    while (parser_top(me) != NULL)
        parser_pop_element(me);
    if (me->actions != NULL && me->actions->_abort != NULL)
        (*me->actions->_abort)(me->target, e);
    me->size = 0;
    me->state = S_text;
}

const HTStreamClass SGMLParser = {
    "SGMLParser",
    SGML_free,
    SGML_abort,
    SGML_character,
    SGML_string,
    SGML_write
};

HTStream *SGML_new(const SGML_dtd *dtd, HTStructured *target,
                   int extended_html)
{
    struct _HTStream *me = &sgml_stream;
    unsigned char i;

    me->isa = &SGMLParser;
    me->dtd = dtd;
    me->target = target;
    me->actions = (const HTStructuredClass *) target->isa;
    me->current_tag = NULL;
    me->unknown_tag = &HTTag_unrecognized;
    me->size = 0;
    me->depth = 0;
    me->overflow = NULL;
    me->state = S_text;
    me->current_attr = 0xFF;
    me->is_hex = 0;
    me->excl_dashes = 0;
    me->comment_dashes = 0;
    me->decl_quote = 0;
    me->decl_bracket = 0;
    sgml_buf[0] = 0;
    for (i = 0; i < MAX_PARSER_ATTRS; ++i) {
        me->present[i] = FALSE;
        sgml_value_buf[i][0] = 0;
        me->value_ptrs[i] = sgml_value_buf[i];
    }
    (void)extended_html;
    return (HTStream *) me;
}
