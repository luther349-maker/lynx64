/*
 * Streaming HTML -> 40-column page renderer for Lynx64.
 *
 * The document is tokenized by the trimmed Lynx-derived SGML parser in
 * src/lynx/SGML.c using the compact DTD in src/lynx/HTMLDTD.c.  This file
 * implements the HTStructured callback target (element/entity/text events)
 * and handles 40-column layout, wrapping, links, and page truncation.
 *
 * Images are intentionally not rendered; <img> is accepted as an empty
 * element by the parser and ignored here.
 */
#include "html.h"
#include "util.h"
#include "url.h"
#include <HTUtils.h>
#include <HTStream.h>
#include <HTMLDTD.h>
#include <SGML.h>

char html_title[MAX_TITLE + 1];
unsigned char html_truncated;

static Page *P;
static char base_url[MAX_URL];
static char href_buf[MAX_URL];
static HTStream *parser;
static HTStructured html_target;

static char cur_line[SCREEN_W];
static unsigned char cur_links[SCREEN_W];
static unsigned char cur_len;
static unsigned char pend_space;
static unsigned char pre_mode;
static unsigned char plain_mode;
static unsigned char heading;
static unsigned char wrap_indent;
static unsigned char list_depth;
static unsigned char list_type[4];
static unsigned int list_count[4];
static unsigned char in_table;
static unsigned char table_cells;
static unsigned char in_title;
static unsigned char title_len;
static unsigned char skip_text;
static unsigned char select_depth;
static unsigned char a_depth;
static unsigned char cur_mark;
static unsigned char cur_has_mark;
static unsigned char cur_form;
static unsigned char page_full;
static const char *tb_ptr;
static unsigned int tb_left;

/* Continuation fetch state: re-parse from the start and discard the first
   line_skip rendered lines before collecting the next page. */
static unsigned int line_skip;
static unsigned int skipped_lines;
static unsigned char last_blank;

/* forward declarations */
static unsigned char is_collecting(void)
{
    return (unsigned char)(skipped_lines >= line_skip);
}

static void commit_partial(unsigned char len);
static void wrap_full_line(void);
static void flush_current_line(void);
static void line_break(void);
static void paragraph_break(void);
static void emit_raw_char(unsigned char c);
static void emit_text_char(unsigned char c);
static void handle_text_byte(unsigned char c);
static void plain_feed(unsigned char c);
static void target_text_byte(unsigned char c);
static void target_text_block(const char *s, int len);
static void start_form(const BOOL *attribute_present,
                       STRING2PTR attribute_value);
static void handle_input(const BOOL *attribute_present,
                         STRING2PTR attribute_value);

static void html_put_character(HTStructured *me, int ch);
static void html_put_string(HTStructured *me, const char *str);
static void html_put_block(HTStructured *me, const char *str, int len);
static int html_start_element(HTStructured *me, int element_number,
                              const BOOL *attribute_present,
                              STRING2PTR attribute_value,
                              int charset, char **include);
static int html_end_element(HTStructured *me, int element_number,
                            char **include);
static int html_put_entity(HTStructured *me, int entity_number);

static const HTStructuredClass html_actions = {
    "Lynx64Renderer",
    NULL,
    NULL,
    html_put_character,
    html_put_string,
    html_put_block,
    html_start_element,
    html_end_element,
    html_put_entity
};

static void init_common(Page *p, const char *base, unsigned int skip_lines)
{
    unsigned char i;
    P = p;
    page_reset(P);
    u_strcpy(base_url, base, MAX_URL);
    parser = NULL;
    cur_len = 0;
    pend_space = 0;
    pre_mode = 0;
    plain_mode = 0;
    heading = 0;
    wrap_indent = 0;
    list_depth = 0;
    for (i = 0; i < 4; ++i) {
        list_type[i] = 0;
        list_count[i] = 0;
    }
    in_table = 0;
    table_cells = 0;
    in_title = 0;
    title_len = 0;
    skip_text = 0;
    select_depth = 0;
    a_depth = 0;
    html_title[0] = 0;
    html_truncated = 0;
    cur_mark = 0;
    cur_has_mark = 0;
    cur_form = 0xFF;
    page_full = 0;
    line_skip = skip_lines;
    skipped_lines = 0;
    last_blank = 1;
    for (i = 0; i < SCREEN_W; ++i) {
        cur_line[i] = ' ';
        cur_links[i] = 0;
    }
}

void html_begin(Page *p, const char *base, unsigned int skip_lines)
{
    init_common(p, base, skip_lines);
    html_target.isa = &html_actions;
    parser = SGML_new(&HTML_dtd, &html_target, 0);
}

void html_begin_plain(Page *p, const char *base, unsigned int skip_lines)
{
    init_common(p, base, skip_lines);
    plain_mode = 1;
    pre_mode = 1;
}

static unsigned char add_output_line(const char *line,
                                     const unsigned char *marks,
                                     unsigned char len)
{
    if (skipped_lines < line_skip) {
        last_blank = (unsigned char)(len == 0);
        ++skipped_lines;
        return 1;
    }
    if (P->line_count >= MAX_PAGE_LINES) {
        page_full = 1;
        return 0;
    }
    if (!page_add_line(P, line, marks, len)) {
        page_full = 1;
        return 0;
    }
    last_blank = (unsigned char)(len == 0);
    return 1;
}

static void commit_partial(unsigned char len)
{
    (void)add_output_line(cur_line, cur_has_mark ? cur_links : NULL, len);
}

static void wrap_full_line(void)
{
    unsigned char i, sp, n, ins;

    if (cur_len < SCREEN_W)
        return;
    sp = 0;
    for (i = SCREEN_W - 1; i > 0; --i) {
        if (cur_line[i] == ' ') {
            sp = i;
            break;
        }
    }
    if (sp > 0) {
        commit_partial(sp);
        n = (unsigned char)(SCREEN_W - (sp + 1));
        for (i = 0; i < n; ++i) {
            cur_line[i] = cur_line[sp + 1 + i];
            cur_links[i] = cur_links[sp + 1 + i];
        }
        cur_len = n;
        ins = wrap_indent;
        if (ins > (unsigned char)(SCREEN_W - cur_len))
            ins = (unsigned char)(SCREEN_W - cur_len);
        if (ins > 0) {
            for (i = cur_len; i > 0; --i) {
                cur_line[i - 1 + ins] = cur_line[i - 1];
                cur_links[i - 1 + ins] = cur_links[i - 1];
            }
            for (i = 0; i < ins; ++i) {
                cur_line[i] = ' ';
                cur_links[i] = 0;
            }
            cur_len = (unsigned char)(cur_len + ins);
        }
    } else {
        commit_partial(SCREEN_W);
        cur_len = 0;
        cur_has_mark = 0;
        ins = wrap_indent;
        if (ins > SCREEN_W)
            ins = SCREEN_W;
        for (i = 0; i < ins; ++i) {
            cur_line[i] = ' ';
            cur_links[i] = 0;
        }
        cur_len = ins;
    }
    pend_space = 0;
}

static void flush_current_line(void)
{
    if (cur_len > 0)
        commit_partial(cur_len);
    cur_len = 0;
    pend_space = 0;
    cur_has_mark = 0;
}

static void line_break(void)
{
    flush_current_line();
}

static void paragraph_break(void)
{
    if (cur_len > 0)
        flush_current_line();
    pend_space = 0;
    if (page_full)
        return;
    if (!last_blank) {
        if (!add_output_line(cur_line, NULL, 0))
            page_full = 1;
    }
}

static void emit_raw_char(unsigned char c)
{
    if (page_full)
        return;
    if (cur_len >= SCREEN_W)
        wrap_full_line();
    if (cur_len >= SCREEN_W)
        wrap_full_line();
    if (cur_len < SCREEN_W) {
        cur_line[cur_len] = (char)c;
        cur_links[cur_len] = cur_mark;
        ++cur_len;
    }
}

static void emit_text_char(unsigned char c)
{
    if (page_full)
        return;
    if (heading && c >= 'a' && c <= 'z')
        c = u_upper(c);

    if (pend_space) {
        pend_space = 0;
        if (cur_len >= SCREEN_W)
            wrap_full_line();
        if (cur_len > 0) {
            if (cur_len >= SCREEN_W)
                wrap_full_line();
            if (cur_len < SCREEN_W) {
                cur_line[cur_len] = ' ';
                cur_links[cur_len] = cur_mark;
                ++cur_len;
            }
        }
    }
    if (cur_len >= SCREEN_W)
        wrap_full_line();
    if (cur_len >= SCREEN_W)
        wrap_full_line();
    if (cur_len < SCREEN_W) {
        cur_line[cur_len] = (char)c;
        cur_links[cur_len] = cur_mark;
        ++cur_len;
    }
}

static void title_space(void)
{
    if (title_len > 0 && title_len < MAX_TITLE &&
        html_title[title_len - 1] != ' ') {
        html_title[title_len++] = ' ';
        html_title[title_len] = 0;
    }
}

static void handle_text_byte(unsigned char c)
{
    if (in_title) {
        if (u_isspace(c)) {
            title_space();
        } else if (u_isprint(c)) {
            if (title_len < MAX_TITLE) {
                html_title[title_len++] = (char)c;
                html_title[title_len] = 0;
            }
        }
        return;
    }
    if (u_isspace(c)) {
        if (pre_mode) {
            emit_raw_char(' ');
        } else if (cur_len > 0) {
            pend_space = 1;
        }
        return;
    }
    if (!u_isprint(c))
        return;
    if (pre_mode)
        emit_raw_char(c);
    else
        emit_text_char(c);
}

static void target_text_byte(unsigned char c)
{
    unsigned char i;

    if (skip_text || select_depth != 0 || page_full)
        return;
    if (c == '\012') {
        if (pre_mode && !in_title)
            line_break();
        else
            handle_text_byte(' ');
    } else if (c == '\015') {
        /* ignore CR */
    } else if (c == '\t') {
        if (pre_mode && !in_title) {
            for (i = 0; i < 8; ++i) {
                emit_raw_char(' ');
                if ((cur_len & 7) == 0 || page_full)
                    break;
            }
        } else {
            handle_text_byte(' ');
        }
    } else {
        handle_text_byte(c);
    }
}

/* Process a run of body text without per-byte callback overhead.
 * The common path (normal flow text) collapses whitespace and wraps lines
 * directly; preformatted text and <title> use the full per-byte handler.
 */
static void target_text_block(const char *s, int len)
{
    int i;
    unsigned char c;

    if (skip_text || select_depth != 0 || page_full)
        return;
    if (pre_mode || in_title) {
        for (i = 0; i < len; ++i)
            target_text_byte((unsigned char)s[i]);
        return;
    }
    tb_ptr = s;
    tb_left = (unsigned int)len;
    while (tb_left != 0) {
        c = (unsigned char)*tb_ptr++;
        --tb_left;
        if (c >= 0x21 && c <= 0x5F) {
            /* common PETSCII printable */
        } else if (c >= 0xA0 && c <= 0xDF) {
            /* extended/uppercase PETSCII printable */
        } else if (c == ' ' || c == '\012' || c == '\t' ||
                   c == '\014' || c == '\013') {
            if (cur_len != 0)
                pend_space = 1;
            continue;
        } else {
            continue;
        }
        if (heading && c >= 'a' && c <= 'z')
            c = (unsigned char)(c | 0x80);
        if (pend_space) {
            pend_space = 0;
            if (cur_len >= SCREEN_W)
                wrap_full_line();
            if (cur_len != 0) {
                cur_line[cur_len] = ' ';
                cur_links[cur_len] = cur_mark;
                ++cur_len;
            }
        }
        if (cur_len >= SCREEN_W) {
            wrap_full_line();
            if (page_full)
                return;
        }
        cur_line[cur_len] = (char)c;
        cur_links[cur_len] = cur_mark;
        ++cur_len;
    }
}

static void decode_attr_value(const char *src, char *dst, unsigned char max)
{
    unsigned char w = 0;
    unsigned char n, i, d, ok;
    char ent[12];
    char scratch[4];
    unsigned int code;
    const char *rep;
    unsigned char h;

    while (*src != 0 && w < (unsigned char)(max - 1)) {
        if (*src == '&') {
            n = 0;
            i = 1;
            while (src[i] != 0 && src[i] != ';' && src[i] != '&' &&
                   n < (unsigned char)(sizeof(ent) - 1)) {
                ent[n++] = src[i++];
            }
            if (src[i] == ';' && n > 0) {
                ent[n] = 0;
                rep = NULL;
                if (ent[0] == '#') {
                    code = 0;
                    ok = 0;
                    if ((ent[1] == 'x' || ent[1] == 'X') && n > 2) {
                        ok = 1;
                        for (d = 2; d < n; ++d) {
                            h = u_lower((unsigned char)ent[d]);
                            if (h >= '0' && h <= '9')
                                h = (unsigned char)(h - '0');
                            else if (h >= 'a' && h <= 'f')
                                h = (unsigned char)(h - 'a' + 10);
                            else {
                                ok = 0;
                                break;
                            }
                            if (code <= 0x0FFFU)
                                code = (unsigned int)((code << 4) | h);
                            else
                                ok = 0;
                        }
                    } else if (n > 1) {
                        ok = 1;
                        for (d = 1; d < n; ++d) {
                            if (!u_isdigit((unsigned char)ent[d])) {
                                ok = 0;
                                break;
                            }
                            if (code <= 6553U)
                                code = code * 10U +
                                       (unsigned int)(ent[d] - '0');
                            else
                                ok = 0;
                        }
                    }
                    if (ok)
                        rep = HTMLEntityNumeric(code, scratch);
                } else {
                    rep = HTMLEntityText(ent);
                }
                if (rep != NULL) {
                    src += (unsigned char)(i + 1);
                    while (*rep != 0 &&
                           w < (unsigned char)(max - 1))
                        dst[w++] = *rep++;
                    continue;
                }
            }
        }
        dst[w++] = *src++;
    }
    dst[w] = 0;
}

static void start_link(const BOOL *attribute_present,
                       STRING2PTR attribute_value)
{
    char resolved[MAX_URL];
    unsigned char uidx, cidx;

    if (is_collecting() && cur_mark == 0 && attribute_present != NULL &&
        attribute_present[HTML_A_HREF]) {
        decode_attr_value(attribute_value[HTML_A_HREF], href_buf, MAX_URL);
        if (href_buf[0] != 0 &&
            url_resolve(base_url, href_buf, resolved, MAX_URL)) {
            uidx = page_add_url(P, resolved);
            if (uidx != 0xFF) {
                cidx = page_add_control(P, CTRL_LINK, uidx);
                if (cidx != 0xFF) {
                    cur_mark = (unsigned char)(cidx + 1);
                    cur_has_mark = 1;
                }
            }
        }
    }
}

static void start_form(const BOOL *attribute_present,
                       STRING2PTR attribute_value)
{
    char resolved[MAX_URL];
    unsigned char uidx, fidx, flags = 0;

    cur_form = 0xFF;
    if (attribute_present != NULL &&
        attribute_present[HTML_FORM_ACTION]) {
        decode_attr_value(attribute_value[HTML_FORM_ACTION], href_buf,
                          MAX_URL);
    } else {
        href_buf[0] = 0;
    }
    if (href_buf[0] == 0)
        u_strcpy(resolved, base_url, sizeof(resolved));
    else if (!url_resolve(base_url, href_buf, resolved, sizeof(resolved)))
        return;
    if (resolved[0] == 0)
        return;
    uidx = page_add_url(P, resolved);
    if (uidx == 0xFF)
        return;
    if (attribute_present != NULL &&
        attribute_present[HTML_FORM_METHOD] &&
        u_streq_ci(attribute_value[HTML_FORM_METHOD], "post"))
        flags = FORM_POST;
    fidx = page_add_form(P, uidx, flags);
    cur_form = fidx;
}

static unsigned char input_type_is_text(const char *t)
{
    if (t[0] == 0)
        return 1;
    if (u_streq_ci(t, "text") || u_streq_ci(t, "search") ||
        u_streq_ci(t, "email") || u_streq_ci(t, "url") ||
        u_streq_ci(t, "tel") || u_streq_ci(t, "number"))
        return 1;
    return 0;
}

static void emit_submit_button(const char *label)
{
    const char *p = label;
    unsigned char cidx = 0, saved = 0, n, i;
    unsigned char collect = is_collecting();

    if (collect) {
        cidx = page_add_control(P, CTRL_SUBMIT, cur_form);
        if (cidx == 0xFF)
            return;
    }
    while (*p == ' ')
        ++p;
    n = u_strlen(p);
    while (n > 0 && p[n - 1] == ' ')
        --n;
    if (n == 0) {
        p = "Submit";
        n = u_strlen(p);
    }
    if (n > 24)
        n = 24;
    if (collect) {
        saved = cur_mark;
        cur_mark = (unsigned char)(cidx + 1);
        cur_has_mark = 1;
    }
    emit_text_char('[');
    for (i = 0; i < n; ++i)
        emit_text_char((unsigned char)p[i]);
    emit_text_char(']');
    if (collect)
        cur_mark = saved;
}

static void handle_input(const BOOL *attribute_present,
                         STRING2PTR attribute_value)
{
    const char *type = "text";
    const char *field_val;
    char name[FIELD_NAME_MAX + 1];
    char value[FIELD_VALUE_MAX + 1];
    unsigned char fidx, cidx, saved = 0, i, start_col;

    if (cur_form == 0xFF || attribute_present == NULL)
        return;
    if (attribute_present[HTML_INPUT_TYPE])
        type = attribute_value[HTML_INPUT_TYPE];

    if (u_streq_ci(type, "submit")) {
        if (attribute_present[HTML_INPUT_VALUE])
            decode_attr_value(attribute_value[HTML_INPUT_VALUE], href_buf,
                              MAX_URL);
        else
            href_buf[0] = 0;
        emit_submit_button(href_buf);
        return;
    }

    name[0] = 0;
    value[0] = 0;
    if (attribute_present[HTML_INPUT_NAME])
        decode_attr_value(attribute_value[HTML_INPUT_NAME], name,
                          sizeof(name));
    if (attribute_present[HTML_INPUT_VALUE])
        decode_attr_value(attribute_value[HTML_INPUT_VALUE], value,
                          sizeof(value));

    if (u_streq_ci(type, "hidden")) {
        if (is_collecting() && P->field_count < MAX_FIELDS)
            (void)page_add_field(P, FIELD_HIDDEN, cur_form, name, value, 0);
        return;
    }
    if (!input_type_is_text(type))
        return;
    if (is_collecting() &&
        (P->field_count >= MAX_FIELDS || P->control_count >= MAX_CONTROLS))
        return;

    if (pend_space) {
        pend_space = 0;
        if (cur_len >= SCREEN_W)
            wrap_full_line();
        if (cur_len > 0 && cur_len < SCREEN_W) {
            cur_line[cur_len] = ' ';
            cur_links[cur_len] = cur_mark;
            ++cur_len;
        }
    }
    if (cur_len > (unsigned char)(SCREEN_W - (TEXT_BOX_WIDTH + 2)))
        flush_current_line();
    if (is_collecting()) {
        if (page_full || P->line_count >= MAX_PAGE_LINES) {
            page_full = 1;
            return;
        }
    }
    field_val = value;
    if (is_collecting()) {
        start_col = cur_len;
        fidx = page_add_field(P, FIELD_TEXT, cur_form, name, value,
                              TEXT_BOX_WIDTH);
        cidx = page_add_control(P, CTRL_TEXT, fidx);
        if (fidx == 0xFF || cidx == 0xFF)
            return;
        page_set_field_pos(P, fidx, P->line_count, start_col);
        field_val = P->fields[fidx].value;
        saved = cur_mark;
        cur_mark = (unsigned char)(cidx + 1);
        cur_has_mark = 1;
    }
    emit_raw_char('[');
    for (i = 0; i < TEXT_BOX_WIDTH; ++i)
        emit_raw_char((i < u_strlen(field_val)) ?
                      (unsigned char)field_val[i] : ' ');
    emit_raw_char(']');
    if (is_collecting())
        cur_mark = saved;
    flush_current_line();
}

static void handle_block_flush(void)
{
    if (cur_len > 0)
        flush_current_line();
}

static int html_start_element(HTStructured *me, int element_number,
                              const BOOL *attribute_present,
                              STRING2PTR attribute_value,
                              int charset, char **include)
{
    unsigned char i, idx;
    char numbuf[6];

    (void)me;
    (void)charset;
    (void)include;
    if (page_full)
        return 0;

    switch (element_number) {
    case HTML_P:
        paragraph_break();
        break;
    case HTML_BR:
        line_break();
        break;
    case HTML_HR:
        paragraph_break();
        for (i = 0; i < SCREEN_W; ++i)
            emit_raw_char('-');
        flush_current_line();
        paragraph_break();
        break;
    case HTML_H1:
    case HTML_H2:
    case HTML_H3:
    case HTML_H4:
    case HTML_H5:
    case HTML_H6:
        paragraph_break();
        heading = (unsigned char)(element_number - HTML_H1 + 1);
        break;
    case HTML_UL:
    case HTML_OL:
        paragraph_break();
        if (list_depth < 4) {
            list_type[list_depth] = (element_number == HTML_OL) ? 1 : 0;
            list_count[list_depth] = 0;
            ++list_depth;
            wrap_indent = (unsigned char)(list_depth * 2);
        }
        break;
    case HTML_LI:
        if (cur_len > 0)
            flush_current_line();
        pend_space = 0;
        idx = (list_depth > 0) ? (unsigned char)(list_depth - 1) : 0;
        for (i = 0; i < (unsigned char)(idx * 2) && i < SCREEN_W; ++i)
            emit_raw_char(' ');
        if (list_depth > 0 && list_type[list_depth - 1] == 1) {
            ++list_count[list_depth - 1];
            u_itoa(list_count[list_depth - 1], numbuf);
            for (i = 0; numbuf[i] != 0; ++i)
                emit_raw_char((unsigned char)numbuf[i]);
            emit_raw_char('.');
            emit_raw_char(' ');
        } else {
            emit_raw_char('*');
            emit_raw_char(' ');
        }
        break;
    case HTML_PRE:
    case HTML_XMP:
    case HTML_LISTING:
        paragraph_break();
        pre_mode = 1;
        break;
    case HTML_TABLE:
        paragraph_break();
        in_table = 1;
        table_cells = 0;
        break;
    case HTML_TR:
        if (cur_len > 0)
            flush_current_line();
        table_cells = 0;
        break;
    case HTML_TD:
    case HTML_TH:
        if (in_table && table_cells > 0) {
            emit_text_char('|');
            pend_space = 1;
        }
        ++table_cells;
        break;
    case HTML_BLOCKQUOTE:
        paragraph_break();
        break;
    case HTML_DIV:
    case HTML_SECTION:
    case HTML_ARTICLE:
    case HTML_HEADER:
    case HTML_FOOTER:
    case HTML_MAIN:
    case HTML_ASIDE:
    case HTML_NAV:
    case HTML_FIGURE:
    case HTML_FIGCAPTION:
    case HTML_FIELDSET:
    case HTML_ADDRESS:
    case HTML_CENTER:
    case HTML_DL:
    case HTML_DT:
    case HTML_DD:
        handle_block_flush();
        break;
    case HTML_A:
        if (a_depth < 255)
            ++a_depth;
        if (a_depth == 1)
            start_link(attribute_present, attribute_value);
        break;
    case HTML_FORM:
        handle_block_flush();
        start_form(attribute_present, attribute_value);
        break;
    case HTML_INPUT:
        handle_input(attribute_present, attribute_value);
        break;
    case HTML_SELECT:
        handle_block_flush();
        if (select_depth < 255)
            ++select_depth;
        break;
    case HTML_TITLE:
        in_title = 1;
        title_len = 0;
        html_title[0] = 0;
        break;
    case HTML_SCRIPT:
    case HTML_STYLE:
        skip_text = 1;
        break;
    case HTML_IMG:
        /* Images are intentionally omitted in this 40-column port. */
        break;
    default:
        break;
    }
    return 0;
}

static int html_end_element(HTStructured *me, int element_number,
                            char **include)
{
    (void)me;
    (void)include;
    if (page_full)
        return 0;

    switch (element_number) {
    case HTML_P:
        paragraph_break();
        break;
    case HTML_H1:
    case HTML_H2:
    case HTML_H3:
    case HTML_H4:
    case HTML_H5:
    case HTML_H6:
        if (heading) {
            paragraph_break();
            heading = 0;
        }
        break;
    case HTML_UL:
    case HTML_OL:
        if (cur_len > 0)
            flush_current_line();
        if (list_depth > 0)
            --list_depth;
        wrap_indent = (unsigned char)(list_depth * 2);
        paragraph_break();
        break;
    case HTML_PRE:
    case HTML_XMP:
    case HTML_LISTING:
        if (cur_len > 0)
            flush_current_line();
        pre_mode = 0;
        paragraph_break();
        break;
    case HTML_TABLE:
        if (cur_len > 0)
            flush_current_line();
        in_table = 0;
        table_cells = 0;
        paragraph_break();
        break;
    case HTML_TR:
        if (cur_len > 0)
            flush_current_line();
        table_cells = 0;
        break;
    case HTML_BLOCKQUOTE:
        paragraph_break();
        break;
    case HTML_DIV:
    case HTML_SECTION:
    case HTML_ARTICLE:
    case HTML_HEADER:
    case HTML_FOOTER:
    case HTML_MAIN:
    case HTML_ASIDE:
    case HTML_NAV:
    case HTML_FIGURE:
    case HTML_FIGCAPTION:
    case HTML_FIELDSET:
    case HTML_ADDRESS:
    case HTML_CENTER:
    case HTML_DL:
    case HTML_DT:
    case HTML_DD:
        handle_block_flush();
        break;
    case HTML_A:
        if (a_depth > 0)
            --a_depth;
        if (a_depth == 0)
            cur_mark = 0;
        break;
    case HTML_FORM:
        handle_block_flush();
        cur_form = 0xFF;
        break;
    case HTML_SELECT:
        if (select_depth > 0)
            --select_depth;
        handle_block_flush();
        break;
    case HTML_TITLE:
        in_title = 0;
        break;
    case HTML_SCRIPT:
    case HTML_STYLE:
        skip_text = 0;
        break;
    default:
        break;
    }
    return 0;
}

static void html_put_character(HTStructured *me, int ch)
{
    (void)me;
    target_text_byte((unsigned char)ch);
}

static void html_put_string(HTStructured *me, const char *str)
{
    (void)me;
    while (*str != 0) {
        target_text_byte((unsigned char)*str);
        ++str;
    }
}

static void html_put_block(HTStructured *me, const char *str, int len)
{
    (void)me;
    target_text_block(str, len);
}

static int html_put_entity(HTStructured *me, int entity_number)
{
    (void)me;
    (void)entity_number;
    return 0;
}

static void plain_feed(unsigned char c)
{
    unsigned char guard;
    if (page_full)
        return;
    if (c == '\012') {
        flush_current_line();
        return;
    } else if (c == '\015') {
        return;
    } else if (!u_isprint(c)) {
        if (c == '\t') {
            guard = 0;
            do {
                emit_raw_char(' ');
                ++guard;
            } while ((cur_len & 7) != 0 && guard < 8 && !page_full);
        }
        return;
    }
    emit_raw_char(c);
}

void html_feed(unsigned char c)
{
    if (page_full)
        return;
    if (plain_mode) {
        plain_feed(c);
        return;
    }
    if (parser != NULL)
        (*parser->isa->put_character)(parser, (int)c);
}

void html_feed_buf(const unsigned char *buf, unsigned char len)
{
    if (page_full)
        return;
    if (plain_mode) {
        while (len != 0) {
            plain_feed(*buf++);
            --len;
            if (page_full)
                return;
        }
        return;
    }
    if (parser != NULL)
        (*parser->isa->put_block)(parser, (const char *)buf, (int)len);
}

void html_feed_str(const char *s)
{
    while (*s != 0) {
        html_feed((unsigned char)*s);
        ++s;
    }
}

void html_end(void)
{
    if (!plain_mode && parser != NULL) {
        (*parser->isa->_free)(parser);
        parser = NULL;
    }
    if (!page_full && cur_len > 0)
        flush_current_line();
    cur_len = 0;
    pend_space = 0;
    html_truncated = page_full;
}
