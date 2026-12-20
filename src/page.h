#ifndef LYNX64_PAGE_H
#define LYNX64_PAGE_H

#include "config.h"

/* Interactive control types stored in Page.controls[].type */
#define CTRL_LINK       0
#define CTRL_TEXT       1
#define CTRL_SUBMIT     2

/* Form field kinds stored in Page.fields[].kind */
#define FIELD_TEXT      0
#define FIELD_HIDDEN    1

/* Form flags stored in Page.form_flags[] */
#define FORM_POST       0x01

/* Linked-cell runs for one line: mark is 0 for none, otherwise
   control index + 1. */
typedef struct {
    unsigned char n;
    unsigned char start[PAGE_RUNS];
    unsigned char len[PAGE_RUNS];
    unsigned char link[PAGE_RUNS];
} PageMarks;

typedef struct {
    unsigned char type;
    unsigned char ref;      /* URL index, field index or form index */
} PageControl;

typedef struct {
    unsigned char kind;
    unsigned char form;
    unsigned char line;
    unsigned char col;
    unsigned char width;    /* inner text box width */
    char name[FIELD_NAME_MAX + 1];
    char value[FIELD_VALUE_MAX + 1];
} PageField;

typedef struct {
    unsigned char line_count;
    unsigned char url_count;
    unsigned char control_count;
    unsigned char field_count;
    unsigned char form_count;
    char lines[MAX_PAGE_LINES][SCREEN_W];
    PageMarks marks[MAX_PAGE_LINES];
    char url_data[URL_ARENA_SIZE];
    unsigned int url_off[MAX_URLS];
    unsigned int url_used;
    PageControl controls[MAX_CONTROLS];
    PageField fields[MAX_FIELDS];
    unsigned char form_action[MAX_FORMS];
    unsigned char form_flags[MAX_FORMS];
} Page;

void page_reset(Page *p);
unsigned char page_add_line(Page *p, const char *line,
                            const unsigned char *marks, unsigned char len);
unsigned char page_line_is_blank(Page *p, unsigned char idx);
unsigned char page_add_url(Page *p, const char *url);
const char *page_url(Page *p, unsigned char idx);
unsigned char page_add_control(Page *p, unsigned char type, unsigned char ref);
unsigned char page_add_field(Page *p, unsigned char kind, unsigned char form,
                             const char *name, const char *value,
                             unsigned char width);
unsigned char page_add_form(Page *p, unsigned char url_idx,
                            unsigned char flags);
void page_update_field(Page *p, unsigned char idx);
void page_set_field_pos(Page *p, unsigned char idx,
                        unsigned char line, unsigned char col);

#endif
