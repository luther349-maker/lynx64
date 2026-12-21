#ifndef LYNX64_UI_H
#define LYNX64_UI_H

#include "page.h"

extern Page page;
extern int ui_selected;
extern unsigned char ui_scroll;
extern char ui_msg[SCREEN_W + 1];
extern char ui_header[SCREEN_W + 1];

void ui_init(void);
void ui_draw(void);
void ui_draw_content(void);
void ui_scroll_content(signed char delta);
void ui_set_selected(int sel);
void ui_draw_link_row(void);
void ui_draw_msg_row(void);
void ui_draw_progress(unsigned char n);
void ui_draw_header_row(void);
void ui_set_header(const char *s);
void ui_set_msg(const char *s);
unsigned char ui_prompt_url(char *buf, unsigned char max, const char *prefill);
unsigned char ui_edit_text(char *buf, unsigned char max, const char *label);
#ifndef LYNX64_ACIA
unsigned char ui_select_baud(unsigned char default_index, const char *dial_target);
#endif
unsigned char key_to_cmd(unsigned char k);

#endif
