/*
 * Direct-screen UI for Lynx64: stock 40x25 VIC-II text mode using the
 * screen matrix at $0400 and color RAM at $D800 (lowercase charset at
 * $1800, D018=$17).
 */
#include "ui.h"
#include "config.h"
#include "util.h"
#include "modem.h"

#define C_BLACK       0
#define C_WHITE       1
#define C_RED         2
#define C_CYAN        3
#define C_BLUE        6
#define C_YELLOW      7
#define C_LIGHT_GREEN 13
#define C_LIGHT_BLUE  14

#define SCREEN_MEM ((volatile unsigned char *)0x0400)
#define COLOR_MEM  ((volatile unsigned char *)0xD800)

extern void screen_scroll_up(void);
extern void screen_scroll_down(void);

Page page;
int ui_selected = -1;
unsigned char ui_scroll = 0;
char ui_msg[SCREEN_W + 1];
char ui_header[SCREEN_W + 1];

static unsigned char ascii_to_screen(unsigned char c)
{
    if (c >= 'a' && c <= 'z')
        return (unsigned char)(c - 'a' + 1);
    if (c >= 'A' && c <= 'Z')
        return (unsigned char)(c - 'A' + 65);
    if (c >= 32 && c <= 63)
        return c;
    switch (c) {
    case '@': return 0;
    case '[': return 27;
    case ']': return 29;
    case '^': return 30;
    case '{': return 40;
    case '}': return 41;
    case '\\': return 47;
    case '`': return 39;
    case '|': return 47;   /* slash-like separator */
    case '_': return 45;
    case '~': return 45;
    default:  return 32;
    }
}

static void put_ascii(unsigned char row, unsigned char col,
                      unsigned char c, unsigned char color,
                      unsigned char rev)
{
    unsigned int off;
    unsigned char code;
    if (row >= 25 || col >= SCREEN_W)
        return;
    off = (unsigned int)row * SCREEN_W + col;
    code = ascii_to_screen(c);
    if (rev)
        code |= 0x80;
    SCREEN_MEM[off] = code;
    COLOR_MEM[off] = color;
}

static void clear_row(unsigned char row, unsigned char color)
{
    unsigned char col;
    for (col = 0; col < SCREEN_W; ++col)
        put_ascii(row, col, ' ', color, 0);
}

static void draw_text(unsigned char row, unsigned char col,
                      const char *s, unsigned char maxcols,
                      unsigned char color, unsigned char rev)
{
    unsigned char i = 0;
    while (i < maxcols && s[i] != 0) {
        put_ascii(row, (unsigned char)(col + i), (unsigned char)s[i],
                  color, rev);
        ++i;
    }
}

void ui_init(void)
{
    unsigned char row;
    *(volatile unsigned char *)0xD020 = C_BLUE;  /* border */
    *(volatile unsigned char *)0xD021 = C_BLUE;  /* background */
    *(volatile unsigned char *)0xD018 = 0x17;    /* lowercase charset at $1800 */
    kbd_reset();                                 /* lock SHIFT+C=, flush keys */
    for (row = 0; row < 25; ++row)
        clear_row(row, C_WHITE);
    ui_header[0] = 0;
    ui_msg[0] = 0;
    ui_selected = -1;
    ui_scroll = 0;
}

void ui_set_header(const char *s)
{
    u_strcpy(ui_header, s, sizeof(ui_header));
}

void ui_set_msg(const char *s)
{
    u_strcpy(ui_msg, s, sizeof(ui_msg));
}

void ui_draw_header_row(void)
{
    unsigned char col;
    unsigned char c;
    unsigned char code;
    unsigned char n = u_strlen(ui_header);
    for (col = 0; col < SCREEN_W; ++col) {
        c = (col < n) ? (unsigned char)ui_header[col] : ' ';
        code = (unsigned char)(ascii_to_screen(c) | 0x80);
        SCREEN_MEM[col] = code;
        COLOR_MEM[col] = C_WHITE;
    }
}

void ui_draw_msg_row(void)
{
    clear_row(ROW_MSG, C_YELLOW);
    draw_text(ROW_MSG, 0, ui_msg, SCREEN_W, C_YELLOW, 0);
}

void ui_draw_progress(unsigned char n)
{
    unsigned char i;

    clear_row(ROW_MSG, C_YELLOW);
    draw_text(ROW_MSG, 0, "Loading [", 9, C_YELLOW, 0);
    for (i = 0; i < 24; ++i)
        put_ascii(ROW_MSG, (unsigned char)(9 + i),
                  (i < n) ? '#' : '.',
                  (i < n) ? C_LIGHT_GREEN : C_YELLOW, 0);
    put_ascii(ROW_MSG, 33, ']', C_YELLOW, 0);
}

static void ui_draw_key_row(void)
{
    clear_row(ROW_KEYS, C_LIGHT_GREEN);
    draw_text(ROW_KEYS, 0, "RET:go/edit SPC:next B:back G:url Q:quit",
              SCREEN_W, C_LIGHT_GREEN, 0);
}

static void draw_content_line(unsigned char r, unsigned int line_idx)
{
    unsigned char c, i, start, end, mark;
    unsigned int base;
    PageMarks *pm;

    base = (unsigned int)(ROW_CONTENT + r) * SCREEN_W;
    if (line_idx < page.line_count) {
        const char *src = page.lines[line_idx];
        for (c = 0; c < SCREEN_W; ++c) {
            SCREEN_MEM[base + c] =
                ascii_to_screen((unsigned char)src[c]);
            COLOR_MEM[base + c] = C_WHITE;
        }
        pm = &page.marks[line_idx];
        for (i = 0; i < pm->n; ++i) {
            start = pm->start[i];
            end = (unsigned char)(start + pm->len[i]);
            if (end > SCREEN_W)
                end = SCREEN_W;
            mark = pm->link[i];
            for (c = start; c < end; ++c) {
                COLOR_MEM[base + c] = C_LIGHT_GREEN;
                if (ui_selected >= 0 &&
                    mark == (unsigned char)(ui_selected + 1))
                    SCREEN_MEM[base + c] |= 0x80;
                else
                    SCREEN_MEM[base + c] &= 0x7F;
            }
        }
    } else {
        for (c = 0; c < SCREEN_W; ++c) {
            SCREEN_MEM[base + c] = ' ';
            COLOR_MEM[base + c] = C_WHITE;
        }
    }
}

void ui_draw_content(void)
{
    unsigned char r;

    for (r = 0; r < CONTENT_ROWS; ++r)
        draw_content_line(r, (unsigned int)ui_scroll + r);
}

void ui_scroll_content(signed char delta)
{
    if (delta > 0) {
        screen_scroll_up();
        draw_content_line((unsigned char)(CONTENT_ROWS - 1),
                          (unsigned int)ui_scroll + CONTENT_ROWS - 1);
    } else if (delta < 0) {
        screen_scroll_down();
        draw_content_line(0, (unsigned int)ui_scroll);
    }
}

void ui_set_selected(int sel)
{
    int old_mark, new_mark;
    unsigned char r, i, c, start, end, mark;
    unsigned int line_idx, base;
    PageMarks *pm;

    old_mark = (ui_selected >= 0 && ui_selected < (int)page.control_count)
               ? (ui_selected + 1) : 0;
    new_mark = (sel >= 0 && sel < (int)page.control_count)
               ? (sel + 1) : 0;
    ui_selected = sel;
    if (old_mark == new_mark)
        return;

    for (r = 0; r < CONTENT_ROWS; ++r) {
        line_idx = (unsigned int)ui_scroll + r;
        if (line_idx >= page.line_count)
            continue;
        base = (unsigned int)(ROW_CONTENT + r) * SCREEN_W;
        pm = &page.marks[line_idx];
        for (i = 0; i < pm->n; ++i) {
            mark = pm->link[i];
            if ((int)mark != old_mark && (int)mark != new_mark)
                continue;
            start = pm->start[i];
            end = (unsigned char)(start + pm->len[i]);
            if (end > SCREEN_W)
                end = SCREEN_W;
            for (c = start; c < end; ++c) {
                if ((int)mark == new_mark)
                    SCREEN_MEM[base + c] |= 0x80;
                else
                    SCREEN_MEM[base + c] &= 0x7F;
            }
        }
    }
}

void ui_draw_link_row(void)
{
    char buf[SCREEN_W + 1];
    char num[6];
    unsigned char n, idx;
    PageControl *ct;
    PageField *f;

    clear_row(ROW_LINK, C_CYAN);
    buf[0] = 0;
    if (ui_selected >= 0 && ui_selected < (int)page.control_count) {
        u_strchar(buf, '[', sizeof(buf));
        u_itoa((unsigned int)(ui_selected + 1), num);
        u_strcat(buf, num, sizeof(buf));
        u_strchar(buf, '/', sizeof(buf));
        u_itoa((unsigned int)page.control_count, num);
        u_strcat(buf, num, sizeof(buf));
        u_strchar(buf, ']', sizeof(buf));
        u_strchar(buf, ' ', sizeof(buf));
        idx = (unsigned char)ui_selected;
        ct = &page.controls[idx];
        if (ct->type == CTRL_LINK) {
            u_strcat(buf, page_url(&page, ct->ref), sizeof(buf));
        } else if (ct->type == CTRL_TEXT) {
            f = &page.fields[ct->ref];
            u_strcat(buf, "Text ", sizeof(buf));
            u_strcat(buf, f->name, sizeof(buf));
            u_strcat(buf, "=", sizeof(buf));
            u_strcat(buf, f->value, sizeof(buf));
        } else if (ct->type == CTRL_SUBMIT) {
            u_strcat(buf, "Submit", sizeof(buf));
            if (ct->ref < page.form_count) {
                n = page.form_action[ct->ref];
                if (n < page.url_count) {
                    u_strcat(buf, ": ", sizeof(buf));
                    u_strcat(buf, page_url(&page, n), sizeof(buf));
                }
            }
        }
    } else if (page.control_count == 0) {
        u_strcpy(buf, "No links or form controls", sizeof(buf));
    }
    n = u_strlen(buf);
    if (n > SCREEN_W)
        n = SCREEN_W;
    draw_text(ROW_LINK, 0, buf, n, C_CYAN, 0);
}

void ui_draw(void)
{
    ui_draw_header_row();
    ui_draw_content();
    ui_draw_link_row();
    ui_draw_msg_row();
    ui_draw_key_row();
    kbd_reset();   /* drop keys typed ahead while the page loaded/redrew */
}

static unsigned char petscii_to_input(unsigned char c)
{
    if (c >= 0xC1 && c <= 0xDA)        /* shifted uppercase letters */
        return c;
    if (c >= 0x20 && c <= 0x5F)        /* PETSCII punctuation/digits/lowercase */
        return c;
    if (c == 0xA4 || c == 0xBF)        /* underscore/backslash */
        return c;
    return 0;
}

unsigned char key_to_cmd(unsigned char k)
{
    if (u_isalpha(k))
        return u_lower(k);
    return 0;
}

static void draw_prompt(const char *buf, unsigned char len)
{
    unsigned char start, i, col, avail;

    clear_row(ROW_MSG, C_YELLOW);
    draw_text(ROW_MSG, 0, "URL:", 4, C_YELLOW, 0);
    avail = (unsigned char)(SCREEN_W - 5);
    start = (len > avail) ? (unsigned char)(len - avail) : 0;
    for (i = start; i < len; ++i)
        put_ascii(ROW_MSG, (unsigned char)(4 + (i - start)),
                  (unsigned char)buf[i], C_WHITE, 0);
    col = (unsigned char)(4 + (len - start));
    put_ascii(ROW_MSG, col, ' ', C_WHITE, 1);   /* cursor block */

    clear_row(ROW_KEYS, C_LIGHT_GREEN);
    draw_text(ROW_KEYS, 0, "RET:go  DEL:erase  RUN/STOP:clear",
              SCREEN_W, C_LIGHT_GREEN, 0);
}

unsigned char ui_prompt_url(char *buf, unsigned char max, const char *prefill)
{
    unsigned char len = 0;
    unsigned char c, ch;

    buf[0] = 0;
    if (prefill != 0) {
        u_strcpy(buf, prefill, max);
        len = u_strlen(buf);
    }
    draw_prompt(buf, len);
    for (;;) {
        c = kbd_get();
        if (c == 0)
            continue;
        if (c == 13)                   /* RETURN */
            break;
        if (c == 3) {                  /* RUN/STOP: clear the input line */
            len = 0;
            buf[0] = 0;
            draw_prompt(buf, len);
            continue;
        }
        if (c == 20 || c == 8) {       /* DEL / backspace */
            if (len > 0) {
                --len;
                buf[len] = 0;
                draw_prompt(buf, len);
            }
            continue;
        }
        ch = petscii_to_input(c);
        if (ch != 0 && len + 1 < max) {
            buf[len++] = (char)ch;
            buf[len] = 0;
            draw_prompt(buf, len);
        }
    }
    ui_draw_msg_row();
    ui_draw_key_row();
    return len;
}

static void draw_text_editor(const char *label, const char *buf,
                             unsigned char len)
{
    unsigned char i, n, start, avail, pos;

    clear_row(ROW_MSG, C_YELLOW);
    n = u_strlen(label);
    if (n == 0) {
        label = "Text";
        n = 4;
    }
    if (n > 10)
        n = 10;
    for (i = 0; i < n; ++i)
        put_ascii(ROW_MSG, i, (unsigned char)label[i], C_LIGHT_GREEN, 0);
    pos = n;
    put_ascii(ROW_MSG, pos, ':', C_YELLOW, 0);
    ++pos;
    put_ascii(ROW_MSG, pos, ' ', C_YELLOW, 0);
    ++pos;

    avail = (unsigned char)(SCREEN_W - pos - 1);
    start = (len > avail) ? (unsigned char)(len - avail) : 0;
    for (i = start; i < len; ++i)
        put_ascii(ROW_MSG, (unsigned char)(pos + (i - start)),
                  (unsigned char)buf[i], C_WHITE, 0);
    put_ascii(ROW_MSG, (unsigned char)(pos + (len - start)),
              ' ', C_WHITE, 1);   /* cursor block */

    clear_row(ROW_KEYS, C_LIGHT_GREEN);
    draw_text(ROW_KEYS, 0, "RET:search DEL:erase RUN/STOP:cancel",
              SCREEN_W, C_LIGHT_GREEN, 0);
}

unsigned char ui_edit_text(char *buf, unsigned char max, const char *label)
{
    char old[FIELD_VALUE_MAX + 1];
    unsigned char len = 0;
    unsigned char c, ch;

    u_strcpy(old, buf, sizeof(old));
    len = u_strlen(buf);
    draw_text_editor(label, buf, len);
    for (;;) {
        c = kbd_get();
        if (c == 0)
            continue;
        if (c == 13) {                 /* RETURN: accept and submit */
            ui_draw_msg_row();
            ui_draw_key_row();
            return 1;
        }
        if (c == 3) {                  /* RUN/STOP: cancel */
            u_strcpy(buf, old, max);
            ui_draw_msg_row();
            ui_draw_key_row();
            return 0;
        }
        if (c == 20 || c == 8) {       /* DEL / backspace */
            if (len > 0) {
                --len;
                buf[len] = 0;
                draw_text_editor(label, buf, len);
            }
            continue;
        }
        ch = petscii_to_input(c);
        if (ch != 0 && len + 1 < max) {
            buf[len++] = (char)ch;
            buf[len] = 0;
            draw_text_editor(label, buf, len);
        }
    }
}

/* --- Startup baud-rate selection screen ---------------------------------- */

static const char *const baud_names[4] = {
    "300", "1200", "2400", "4800"
};

static void draw_baud_screen(unsigned char selected, const char *dial_target)
{
    unsigned char row, i;
    unsigned char rev;
    char line[SCREEN_W + 1];

    for (row = 0; row < 25; ++row)
        clear_row(row, C_WHITE);

    draw_text(ROW_HEADER, 0,
              "LYNX64  Select modem baud rate",
              SCREEN_W, C_WHITE, 1);
    draw_text(2, 0, "UP9600 interface / WiModem-compatible",
              SCREEN_W, C_LIGHT_GREEN, 0);
    draw_text(3, 0, "Pick the rate your adapter is set to:",
              SCREEN_W, C_LIGHT_GREEN, 0);

    for (i = 0; i < 4; ++i) {
        row = (unsigned char)(5 + i * 2);
        line[0] = 0;
        if (i == selected) {
            u_strcpy(line, "> [*] ", sizeof(line));
            rev = 1;
        } else {
            u_strcpy(line, "  [ ] ", sizeof(line));
            rev = 0;
        }
        u_strcat(line, baud_names[i], sizeof(line));
        u_strcat(line, " baud", sizeof(line));
        if (i == DEFAULT_BAUD_INDEX)
            u_strcat(line, "   (default)", sizeof(line));
        draw_text(row, 4, line, SCREEN_W - 4,
                  (i == selected) ? C_YELLOW : C_WHITE, rev);
    }

    u_strcpy(line, "Dial: ", sizeof(line));
    if (dial_target[0] != 0)
        u_strcat(line, dial_target, sizeof(line));
    else
        u_strcat(line, "(none - set URL with G)", sizeof(line));
    draw_text(14, 0, line, SCREEN_W, C_CYAN, 0);

    clear_row(ROW_MSG, C_YELLOW);
    u_strcpy(line, "Selected: ", sizeof(line));
    u_strcat(line, baud_names[selected], sizeof(line));
    u_strcat(line, " baud", sizeof(line));
    draw_text(ROW_MSG, 0, line, SCREEN_W, C_YELLOW, 0);

    clear_row(ROW_KEYS, C_LIGHT_GREEN);
    draw_text(ROW_KEYS, 0, "RETURN:start  UP/DOWN or 1-4:pick",
              SCREEN_W, C_LIGHT_GREEN, 0);
}

unsigned char ui_select_baud(unsigned char default_index, const char *dial_target)
{
    unsigned char selected;
    unsigned char c, cmd;

    selected = (default_index < 4) ? default_index : 3;
    draw_baud_screen(selected, dial_target);
    for (;;) {
        c = kbd_get();
        if (c == 0)
            continue;
        if (c == 13)                   /* RETURN: accept */
            break;
        if (c == 145 || c == 17) {     /* cursor up / down */
            if (c == 145) {
                if (selected == 0)
                    selected = 3;
                else
                    --selected;
            } else {
                if (selected == 3)
                    selected = 0;
                else
                    ++selected;
            }
            draw_baud_screen(selected, dial_target);
            continue;
        }
        if (c >= '1' && c <= '4') {
            selected = (unsigned char)(c - '1');
            draw_baud_screen(selected, dial_target);
            continue;
        }
        cmd = key_to_cmd(c);
        if (cmd == 'k' || cmd == 'j') {
            if (cmd == 'k') {
                if (selected == 0)
                    selected = 3;
                else
                    --selected;
            } else {
                if (selected == 3)
                    selected = 0;
                else
                    ++selected;
            }
            draw_baud_screen(selected, dial_target);
        }
    }
    return selected;
}

