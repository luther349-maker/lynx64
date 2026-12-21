/*
 * Lynx64 - a text web browser for the Commodore 64.
 *
 * Lynx64: 40-column UI, Lynx-derived streaming HTML parser/renderer, and WiModem
 * (Hayes AT) networking over the user-port RS-232 interface.
 */
#include "config.h"
#include "util.h"
#include "url.h"
#include "page.h"
#include "html.h"
#include "modem.h"
#include "ui.h"

extern const char start_url[];

static char current_url[MAX_URL];
static char history[MAX_HISTORY][MAX_URL];
static unsigned char hist_count = 0;
static unsigned char hist_pos = 0;
static unsigned int page_base = 0;

static char g_work[MAX_URL];
static char g_next[MAX_URL];
static char g_host[60];
static char g_port[6];
static unsigned int g_status;
static unsigned char g_chunked;

#define HEADER_LINE_MAX 128

static unsigned char g_dialed;
static unsigned char g_carrier_lost;
static char g_urlbuf[MAX_URL];

static int http_getc(void)
{
    int c = modem_getc();
    if (c >= 0)
        return (int)u_ascii_to_petscii((unsigned char)c);
    return -1;
}

static void show_msg(const char *s)
{
    ui_set_msg(s);
    ui_draw_msg_row();
}

static void header_value(const char *line, unsigned char prefix_len,
                         char *out, unsigned char max)
{
    const char *p = line + prefix_len;
    unsigned char n = 0;
    while (*p == ' ' || *p == '\t')
        ++p;
    while (*p != 0 && *p != '\015' && *p != '\012' && n + 1 < max)
        out[n++] = *p++;
    out[n] = 0;
}

static unsigned char read_headers(void)
{
    unsigned int start = jiffies();
    int c;
    char line[HEADER_LINE_MAX];
    unsigned char len = 0;
    unsigned char overflow = 0;
    unsigned char first = 1;
    const char *p;

    g_status = 0;
    g_chunked = 0;
    g_next[0] = 0;
    g_urlbuf[0] = 0;
    line[0] = 0;
    for (;;) {
        c = http_getc();
        if (c >= 0) {
            start = jiffies();       /* timeout is inactivity, not total size */
            if (c == 13)
                continue;           /* CR: line ends at LF */
            if (c == 10) {
                if (len == 0 && !overflow) {
                    if (!first)
                        return 1;
                    len = 0;
                    overflow = 0;
                    line[0] = 0;
                    continue;
                }
                if (first) {
                    if (!overflow && u_starts_ci(line, "HTTP/")) {
                        first = 0;
                        p = line;
                        while (*p != 0 && *p != ' ')
                            ++p;
                        while (*p == ' ')
                            ++p;
                        g_status = u_atoi(p);
                    }
                } else if (!overflow) {
                    if (u_starts_ci(line, "location:"))
                        header_value(line, 9, g_next, sizeof(g_next));
                    else if (u_starts_ci(line, "content-type:"))
                        header_value(line, 13, g_urlbuf, sizeof(g_urlbuf));
                    else if (u_starts_ci(line, "transfer-encoding:") &&
                             u_contains_ci(line, "chunked"))
                        g_chunked = 1;
                }
                len = 0;
                overflow = 0;
                line[0] = 0;
            } else if (!overflow) {
                if (len + 1 < HEADER_LINE_MAX) {
                    line[len++] = (char)c;
                    line[len] = 0;
                } else {
                    overflow = 1;
                }
            }
        } else if ((unsigned int)(jiffies() - start) >= 900) {
            show_msg("No response from server (timeout)");
            return 0;
        }
    }
}

static char *find_no_carrier(char *s)
{
    while (*s != 0) {
        if (*s == 'N' || *s == 'n') {
            if (u_starts_ci(s, "NO CARRIER"))
                return s;
        }
        ++s;
    }
    return 0;
}

static unsigned char read_body(void)
{
    char *rxbuf = g_urlbuf;
    unsigned int last;
    unsigned char n, hold = 0, i, limit;
    char *p;
    unsigned char prog = 0;
    int c;

    g_carrier_lost = 0;
    ui_draw_progress(0);
    for (;;) {
        n = hold;
        last = jiffies();
        while ((unsigned int)(jiffies() - last) < 180 && n < 64) {
            c = http_getc();
            if (c >= 0) {
                rxbuf[n++] = (char)c;
                last = jiffies();
            }
        }
        if (n == hold)
            break;
        rxbuf[n] = 0;
        p = find_no_carrier(rxbuf);
        if (p != 0) {
            limit = (unsigned char)(p - rxbuf);
            html_feed_buf((const unsigned char *)rxbuf, limit);
            g_carrier_lost = 1;
            hold = 0;
            break;
        }
        if (n <= 10) {
            hold = n;
            break;
        }
        html_feed_buf((const unsigned char *)rxbuf, (unsigned char)(n - 10));
        for (i = 0; i < 10; ++i)
            rxbuf[i] = rxbuf[n - 10 + i];
        hold = 10;
        ++prog;
        if (prog > 24)
            prog = 0;
        ui_draw_progress(prog);
        /* Even when the page has reached MAX_PAGE_LINES, keep draining the
           response so NO CARRIER is consumed and the modem returns cleanly
           to command mode before the next dial.  html_feed() ignores any
           further input once the page is full. */
        if (n < 64)
            break;             /* idle gap after a short chunk */
    }
    if (hold != 0)
        html_feed_buf((const unsigned char *)rxbuf, hold);
    html_end();
    return 1;
}

/* Returns 1 on success; final URL left in g_work. */
static unsigned char fetch_page(const char *start, unsigned int skip_lines)
{
    unsigned char depth;
    unsigned int status;
    unsigned char is_plain;
    unsigned char res;

    u_strcpy(g_work, start, sizeof(g_work));
    g_dialed = 0;

    for (depth = 0; depth < 4; ++depth) {
        if (u_starts_ci(g_work, "https://")) {
            show_msg("HTTPS needs TLS; not supported on C64");
            return 0;
        }
        if (!u_starts_ci(g_work, "http://")) {
            show_msg("Only http:// URLs are supported");
            return 0;
        }
        if (!url_parse(g_work, g_host, sizeof(g_host), g_port, sizeof(g_port),
                       g_urlbuf, sizeof(g_urlbuf))) {
            show_msg("Invalid or unsupported URL");
            return 0;
        }
        if (!modem_start()) {
#ifdef LYNX64_ACIA
            show_msg("No response from ACIA modem");
#else
            show_msg("No response from WiModem");
#endif
            return 0;
        }

        u_strcpy(ui_header, "LYNX64  Connecting to ", sizeof(ui_header));
        u_strcat(ui_header, g_host, sizeof(ui_header));
        ui_draw_header_row();
        u_strcpy(ui_msg, "Dialing ", sizeof(ui_msg));
        u_strcat(ui_msg, g_host, sizeof(ui_msg));
        u_strcat(ui_msg, ":", sizeof(ui_msg));
        u_strcat(ui_msg, g_port, sizeof(ui_msg));
        ui_draw_msg_row();

        res = modem_dial(g_host, g_port);
        if (res != MODEM_CONNECT) {
            if (res == MODEM_TIMEOUT)
                show_msg("Dial timed out");
            else if (res == MODEM_BUSY)
                show_msg("Line busy");
            else if (res == MODEM_ERROR)
                show_msg("Modem error (host/port?)");
            else
                show_msg("No carrier (could not connect)");
            return 0;
        }
        g_dialed = 1;

        modem_puts("GET ");
        modem_puts(g_urlbuf);
        modem_puts(" HTTP/1.0\015\012Host: ");
        modem_puts(g_host);
        modem_puts("\015\012User-Agent: Lynx64/0.1\015\012Accept: text/html, text/plain\015\012Connection: close\015\012\015\012");
        show_msg("Waiting for response...");

        if (!read_headers()) {
            if (g_dialed) {
                modem_finish();
                g_dialed = 0;
            }
            return 0;
        }

        status = g_status;
        /* Tolerate a dropped digit on the status line (e.g. a serial
           glitch or a truncated status response). */
        if (status >= 20 && status < 30)
            status = 200;
        else if (status >= 30 && status < 40)
            status = 302;
        else if (status >= 40 && status < 50)
            status = 404;

        if (status == 301 || status == 302 || status == 303 ||
            status == 307) {
            if (g_next[0] == 0) {
                show_msg("Redirect without Location");
                modem_finish();
                return 0;
            }
            if (!url_resolve(g_work, g_next, g_urlbuf, sizeof(g_urlbuf))) {
                show_msg("Bad redirect URL");
                modem_finish();
                return 0;
            }
            modem_finish();
            g_dialed = 0;
            u_strcpy(g_work, g_urlbuf, sizeof(g_work));
            continue;
        }

        if (status < 200 || status >= 300) {
            char num[6];
            u_itoa(status, num);
            u_strcpy(ui_msg, "HTTP error ", sizeof(ui_msg));
            u_strcat(ui_msg, num, sizeof(ui_msg));
            ui_draw_msg_row();
            modem_finish();
            g_dialed = 0;
            return 0;
        }

        if (g_chunked) {
            show_msg("Chunked transfer not supported");
            modem_finish();
            g_dialed = 0;
            return 0;
        }

        is_plain = 0;
        if (g_urlbuf[0] == 0 || u_contains_ci(g_urlbuf, "html") ||
            u_contains_ci(g_urlbuf, "application/xhtml")) {
            is_plain = 0;
        } else if (u_contains_ci(g_urlbuf, "plain")) {
            is_plain = 1;
        } else if (u_contains_ci(g_urlbuf, "text")) {
            is_plain = 0;
        } else {
            u_strcpy(ui_msg, "Unsupported content: ", sizeof(ui_msg));
            u_strcat(ui_msg, g_urlbuf, sizeof(ui_msg));
            ui_draw_msg_row();
            modem_finish();
            g_dialed = 0;
            return 0;
        }

        if (is_plain)
            html_begin_plain(&page, g_work, skip_lines);
        else
            html_begin(&page, g_work, skip_lines);

        if (!read_body()) {
            if (g_dialed && !g_carrier_lost) {
                modem_finish();
                g_dialed = 0;
            }
            return 0;
        }
        if (!g_carrier_lost)
            modem_finish();
        g_dialed = 0;
        return 1;
    }
    show_msg("Too many redirects");
    return 0;
}

static void history_push(const char *url)
{
    unsigned char i;
    if (hist_count > 0 && u_streq(history[hist_pos], url))
        return;
    hist_count = (unsigned char)(hist_pos + 1);
    if (hist_count >= MAX_HISTORY) {
        for (i = 1; i < MAX_HISTORY; ++i)
            u_strcpy(history[i - 1], history[i], MAX_URL);
        hist_count = MAX_HISTORY - 1;
    }
    u_strcpy(history[hist_count], url, MAX_URL);
    ++hist_count;
    hist_pos = (unsigned char)(hist_count - 1);
}

static unsigned char do_fetch(const char *url, unsigned int skip_lines)
{
    if (!fetch_page(url, skip_lines))
        return 0;
    u_strcpy(current_url, g_work, sizeof(current_url));
    page_base = skip_lines;
    ui_scroll = 0;
    ui_selected = (page.control_count > 0) ? 0 : -1;

    u_strcpy(ui_header, "LYNX64  ", sizeof(ui_header));
    if (html_title[0] != 0)
        u_strcat(ui_header, html_title, sizeof(ui_header));
    else
        u_strcat(ui_header, current_url, sizeof(ui_header));
    if (html_truncated)
        ui_set_msg("Page truncated; N for more");
    else if (skip_lines > 0)
        ui_set_msg("End of page");
    else
        ui_set_msg("");
    return 1;
}

static void navigate_new(const char *url)
{
    if (do_fetch(url, 0))
        history_push(current_url);
}

static unsigned char append_char(char *dst, unsigned char max, char ch)
{
    unsigned char n = u_strlen(dst);
    if ((unsigned int)n + 2 > max)
        return 0;
    dst[n] = ch;
    dst[n + 1] = 0;
    return 1;
}

static unsigned char query_safe_ascii(unsigned char c)
{
    return ((c >= 0x30 && c <= 0x39) ||
            (c >= 0x41 && c <= 0x5A) ||
            (c >= 0x61 && c <= 0x7A) ||
            c == 0x2D || c == 0x5F || c == 0x2E || c == 0x7E) ? 1 : 0;
}

static unsigned char append_encoded(char *dst, unsigned char max,
                                    const char *s)
{
    static const char hex[] = "0123456789ABCDEF";
    unsigned char c, a, h;

    while (*s != 0) {
        c = (unsigned char)*s++;
        a = u_petscii_to_ascii(c);
        if (a == 0x20) {
            if (!append_char(dst, max, '+'))
                return 0;
        } else if (query_safe_ascii(a)) {
            if (!append_char(dst, max, (char)c))
                return 0;
        } else {
            if (!append_char(dst, max, '%'))
                return 0;
            h = (unsigned char)(a >> 4);
            if (!append_char(dst, max, hex[h]))
                return 0;
            h = (unsigned char)(a & 0x0F);
            if (!append_char(dst, max, hex[h]))
                return 0;
        }
    }
    return 1;
}

static unsigned char submit_form(unsigned char form_idx)
{
    unsigned char i, sep, first, n;
    char *dst = g_urlbuf;
    const unsigned int max = sizeof(g_urlbuf);
    PageField *f;

    if (form_idx >= page.form_count) {
        show_msg("No form to submit");
        return 0;
    }
    if (page.form_flags[form_idx] & FORM_POST) {
        show_msg("POST forms not supported");
        return 0;
    }
    u_strcpy(dst, page_url(&page, page.form_action[form_idx]), sizeof(g_urlbuf));
    first = 1;
    sep = 0;
    for (i = 0; i < page.field_count; ++i) {
        f = &page.fields[i];
        if (f->form != form_idx || f->name[0] == 0)
            continue;
        if (first) {
            n = u_strlen(dst);
            if (n > 0 && (dst[n - 1] == '?' || dst[n - 1] == '&'))
                sep = 0;
            else
                sep = (u_find_ci(dst, "?") != 0) ? '&' : '?';
            first = 0;
        } else {
            sep = '&';
        }
        if (sep != 0 && !append_char(dst, (unsigned char)max, (char)sep))
            goto too_long;
        if (!append_encoded(dst, (unsigned char)max, f->name))
            goto too_long;
        if (!append_char(dst, (unsigned char)max, '='))
            goto too_long;
        if (!append_encoded(dst, (unsigned char)max, f->value))
            goto too_long;
    }
    navigate_new(dst);
    return 1;

too_long:
    show_msg("Form URL too long");
    return 0;
}

static void show_scroll_status(void)
{
    unsigned int a, b, total;
    char num[6];
    a = page_base + (unsigned int)ui_scroll + 1;
    b = page_base + (unsigned int)ui_scroll + CONTENT_ROWS;
    total = page_base + (unsigned int)page.line_count;
    if (b > total)
        b = total;
    ui_msg[0] = 0;
    u_strcpy(ui_msg, "Lines ", sizeof(ui_msg));
    u_itoa(a, num);
    u_strcat(ui_msg, num, sizeof(ui_msg));
    u_strcat(ui_msg, "-", sizeof(ui_msg));
    u_itoa(b, num);
    u_strcat(ui_msg, num, sizeof(ui_msg));
    u_strcat(ui_msg, " of ", sizeof(ui_msg));
    u_itoa(total, num);
    u_strcat(ui_msg, num, sizeof(ui_msg));
    if (html_truncated)
        u_strcat(ui_msg, "+ N:more", sizeof(ui_msg));
    ui_draw_msg_row();
}

static void welcome_load(void)
{
    static const char welcome[] =
        "<title>Lynx64 Home</title>"
        "<h1>Lynx64 Home</h1>"
        "<form action=\"http://frogfind.com/\" method=\"get\">"
        "<p>Search web: <input type=\"text\" name=\"q\"></p>"
        "</form>"
        "<p><b>Keys:</b></p>"
        "<ul>"
        "<li>RET open / SPC next / P prev</li>"
        "<li>B back / H home / R reload</li>"
        "<li>N more / G URL / Q quit</li>"
        "<li>J down / K up / cursors</li>"
        "</ul>"
        "<ul>"
        "<li><a href=\"http://theoldnet.com/\">The Old Net</a> - retro web proxy</li>"
        "</ul>";
    html_begin(&page, "", 0);
    html_feed_str(welcome);
    html_end();
    ui_selected = -1;
    ui_scroll = 0;
    ui_set_header("LYNX64  text web browser for C64");
    ui_set_msg("SPACE:select  RET:open/edit  G:url");
}

static void goto_home(void)
{
    welcome_load();
    current_url[0] = 0;
    page_base = 0;
    ui_draw();
}

static void scroll_by(int delta)
{
    unsigned int max_scroll;
    unsigned char moved = 0;

    max_scroll = (page.line_count > CONTENT_ROWS) ?
                 (unsigned int)(page.line_count - CONTENT_ROWS) : 0;
    if (delta < 0) {
        if (ui_scroll > 0) {
            --ui_scroll;
            moved = 1;
        }
    } else {
        if ((unsigned int)ui_scroll < max_scroll) {
            ++ui_scroll;
            moved = 1;
        }
    }
    if (!moved)
        return;
    ui_scroll_content((signed char)delta);
    show_scroll_status();
}

void main(void)
{
    unsigned char c, cmd;
    const char *boot_url = start_url;
#ifndef LYNX64_ACIA
    unsigned char baud;
#endif

    g_next[0] = 0;
    if (boot_url[0] != 0 &&
        url_prepare_input(boot_url, g_urlbuf, sizeof(g_urlbuf)) &&
        url_parse(g_urlbuf, g_host, sizeof(g_host), g_port, sizeof(g_port),
                  g_next, sizeof(g_next))) {
        u_strcpy(g_next, g_host, sizeof(g_next));
        u_strcat(g_next, ":", sizeof(g_next));
        u_strcat(g_next, g_port, sizeof(g_next));
    }

    ui_init();
#ifndef LYNX64_ACIA
    baud = ui_select_baud(DEFAULT_BAUD_INDEX, g_next);
    modem_set_baud(baud);
    ui_init();
#endif
    welcome_load();
    ui_draw();

    if (boot_url[0] != 0) {
        show_msg("Autostarting...");
        url_prepare_input(boot_url, g_urlbuf, sizeof(g_urlbuf));
        navigate_new(g_urlbuf);
        ui_draw();
    }

    for (;;) {
        c = kbd_get();
        if (c == 0)
            continue;

        if (c == 13) {                 /* RETURN: open selected control */
            if (ui_selected >= 0 &&
                ui_selected < (int)page.control_count) {
                PageControl *ct = &page.controls[ui_selected];
                if (ct->type == CTRL_LINK) {
                    u_strcpy(g_urlbuf, page_url(&page, ct->ref),
                             sizeof(g_urlbuf));
                    navigate_new(g_urlbuf);
                    ui_draw();
                } else if (ct->type == CTRL_TEXT) {
                    PageField *f = &page.fields[ct->ref];
                    if (ui_edit_text(f->value, sizeof(f->value),
                                     f->name) > 0) {
                        page_update_field(&page, ct->ref);
                        (void)submit_form(f->form);
                    }
                    ui_draw();
                } else if (ct->type == CTRL_SUBMIT) {
                    if (submit_form(ct->ref))
                        ui_draw();
                    else
                        ui_draw_msg_row();
                }
            } else {
                show_msg("No control selected");
            }
            continue;
        }
        if (c == 32) {                 /* SPACE: next control */
            if (page.control_count == 0) {
                show_msg("No links or forms on this page");
            } else {
                int next = ui_selected + 1;
                if (next >= (int)page.control_count)
                    next = 0;
                ui_set_selected(next);
                ui_set_msg("");
                ui_draw_link_row();
                ui_draw_msg_row();
            }
            continue;
        }
        if (c == 145) {                /* cursor up */
            scroll_by(-1);
            continue;
        }
        if (c == 17) {                 /* cursor down */
            scroll_by(1);
            continue;
        }

        cmd = key_to_cmd(c);
        if (cmd == 'q') {
            modem_stop();
            *(volatile unsigned char *)0x0291 = 0x00;  /* re-enable SHIFT+C= */
            break;
        } else if (cmd == 'p') {               /* previous control */
            if (page.control_count == 0) {
                show_msg("No links or forms on this page");
            } else {
                int prev = (ui_selected < 0) ? (int)page.control_count - 1
                                             : ui_selected - 1;
                if (prev < 0)
                    prev = (int)page.control_count - 1;
                ui_set_selected(prev);
                ui_set_msg("");
                ui_draw_link_row();
                ui_draw_msg_row();
            }
        } else if (cmd == 'h') {               /* built-in home page */
            goto_home();
        } else if (cmd == 'b') {
            if (hist_pos > 0) {
                u_strcpy(g_urlbuf, history[hist_pos - 1], sizeof(g_urlbuf));
                if (do_fetch(g_urlbuf, 0))
                    --hist_pos;
                ui_draw();
            } else {
                show_msg("No previous page");
            }
        } else if (cmd == 'r') {
            if (current_url[0] != 0) {
                u_strcpy(g_urlbuf, current_url, sizeof(g_urlbuf));
                if (do_fetch(g_urlbuf, page_base))
                    u_strcpy(history[hist_pos], current_url, MAX_URL);
                ui_draw();
            } else {
                show_msg("No page loaded yet");
            }
        } else if (cmd == 'n') {
            if (html_truncated && current_url[0] != 0) {
                (void)do_fetch(current_url, page_base + MAX_PAGE_LINES);
                ui_draw();
            } else {
                show_msg("No more lines");
            }
        } else if (cmd == 'k') {
            scroll_by(-1);
        } else if (cmd == 'j') {
            scroll_by(1);
        } else if (cmd == 'g') {
            if (current_url[0] != 0)
                u_strcpy(g_next, current_url, sizeof(g_next));
            else
                u_strcpy(g_next, "http://frogfind.com/", sizeof(g_next));
            ui_set_msg("");
            if (ui_prompt_url(g_urlbuf, sizeof(g_urlbuf), g_next) > 0) {
                if (url_prepare_input(g_urlbuf, g_next, sizeof(g_next))) {
                    u_strcpy(g_urlbuf, g_next, sizeof(g_urlbuf));
                    u_strcpy(ui_msg, "Loading ", sizeof(ui_msg));
                    u_strcat(ui_msg, g_urlbuf, sizeof(ui_msg));
                    ui_draw_msg_row();
                    navigate_new(g_urlbuf);
                } else {
                    show_msg("Empty URL");
                }
                ui_draw();
            }
        }
    }
}
