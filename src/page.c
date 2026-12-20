#include <stddef.h>
#include "page.h"
#include "util.h"

void page_reset(Page *p)
{
    p->line_count = 0;
    p->url_count = 0;
    p->control_count = 0;
    p->field_count = 0;
    p->form_count = 0;
    p->url_used = 0;
}

unsigned char page_add_line(Page *p, const char *line,
                            const unsigned char *marks, unsigned char len)
{
    unsigned char i, j, m, run;
    char *dst;
    PageMarks *pm;
    if (p->line_count >= MAX_PAGE_LINES)
        return 0;
    if (len > SCREEN_W)
        len = SCREEN_W;
    dst = p->lines[p->line_count];
    for (i = 0; i < len; ++i)
        dst[i] = line[i];
    for (; i < SCREEN_W; ++i)
        dst[i] = ' ';

    pm = &p->marks[p->line_count];
    pm->n = 0;
    if (marks != NULL) {
        i = 0;
        while (i < len) {
            m = marks[i];
            if (m == 0) {
                ++i;
                continue;
            }
            j = i + 1;
            while (j < len && marks[j] == m)
                ++j;
            run = pm->n;
            if (run < PAGE_RUNS) {
                pm->start[run] = i;
                pm->len[run] = (unsigned char)(j - i);
                pm->link[run] = m;
                pm->n = (unsigned char)(run + 1);
            }
            i = j;
        }
    }
    p->line_count++;
    return 1;
}

unsigned char page_line_is_blank(Page *p, unsigned char idx)
{
    unsigned char i;
    const char *row;
    if (idx >= p->line_count)
        return 1;
    row = p->lines[idx];
    for (i = 0; i < SCREEN_W; ++i) {
        if (row[i] != ' ')
            return 0;
    }
    return 1;
}

unsigned char page_add_url(Page *p, const char *url)
{
    unsigned char idx, i, n;
    char *dst;
    if (p->url_count >= MAX_URLS)
        return 0xFF;
    n = u_strlen(url);
    if (n >= MAX_URL)
        n = MAX_URL - 1;
    if (p->url_used + (unsigned int)n + 1 > URL_ARENA_SIZE)
        return 0xFF;
    idx = p->url_count++;
    p->url_off[idx] = p->url_used;
    dst = p->url_data + p->url_used;
    for (i = 0; i < n; ++i)
        dst[i] = url[i];
    dst[n] = 0;
    p->url_used += (unsigned int)n + 1;
    return idx;
}

const char *page_url(Page *p, unsigned char idx)
{
    if (idx >= p->url_count)
        return "";
    return p->url_data + p->url_off[idx];
}

unsigned char page_add_control(Page *p, unsigned char type, unsigned char ref)
{
    unsigned char idx;
    if (p->control_count >= MAX_CONTROLS)
        return 0xFF;
    idx = p->control_count++;
    p->controls[idx].type = type;
    p->controls[idx].ref = ref;
    return idx;
}

unsigned char page_add_field(Page *p, unsigned char kind, unsigned char form,
                             const char *name, const char *value,
                             unsigned char width)
{
    unsigned char idx;
    PageField *f;
    if (p->field_count >= MAX_FIELDS)
        return 0xFF;
    idx = p->field_count++;
    f = &p->fields[idx];
    f->kind = kind;
    f->form = form;
    f->line = 0;
    f->col = 0;
    f->width = width;
    u_strcpy(f->name, name, sizeof(f->name));
    u_strcpy(f->value, value, sizeof(f->value));
    return idx;
}

unsigned char page_add_form(Page *p, unsigned char url_idx,
                            unsigned char flags)
{
    unsigned char idx;
    if (p->form_count >= MAX_FORMS)
        return 0xFF;
    idx = p->form_count++;
    p->form_action[idx] = url_idx;
    p->form_flags[idx] = flags;
    return idx;
}

void page_set_field_pos(Page *p, unsigned char idx,
                        unsigned char line, unsigned char col)
{
    if (idx >= p->field_count)
        return;
    p->fields[idx].line = line;
    p->fields[idx].col = col;
}

void page_update_field(Page *p, unsigned char idx)
{
    PageField *f;
    char *row;
    unsigned char i, n;
    if (idx >= p->field_count)
        return;
    f = &p->fields[idx];
    if (f->kind != FIELD_TEXT)
        return;
    if (f->line >= p->line_count)
        return;
    if ((unsigned char)(f->col + f->width + 2) > SCREEN_W)
        return;
    row = p->lines[f->line];
    row[f->col] = '[';
    n = u_strlen(f->value);
    for (i = 0; i < f->width; ++i) {
        row[f->col + 1 + i] = (i < n) ? f->value[i] : ' ';
    }
    row[f->col + 1 + f->width] = ']';
}
