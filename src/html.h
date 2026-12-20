#ifndef LYNX64_HTML_H
#define LYNX64_HTML_H

#include "page.h"

extern char html_title[MAX_TITLE + 1];
extern unsigned char html_truncated;

void html_begin(Page *p, const char *base_url, unsigned int skip_lines);
void html_begin_plain(Page *p, const char *base_url, unsigned int skip_lines);
void html_feed(unsigned char c);
void html_feed_buf(const unsigned char *buf, unsigned char len);
void html_feed_str(const char *s);
void html_end(void);

#endif
