#ifndef LYNX64_UTIL_H
#define LYNX64_UTIL_H

unsigned char u_strlen(const char *s);
void u_strcpy(char *dst, const char *src, unsigned int max);
void u_strcat(char *dst, const char *src, unsigned int max);
void u_strchar(char *dst, unsigned char c, unsigned int max);
unsigned char u_streq(const char *a, const char *b);
unsigned char u_streq_ci(const char *a, const char *b);
unsigned char u_starts_ci(const char *s, const char *prefix);
unsigned char u_contains_ci(const char *s, const char *needle);
const char *u_find_ci(const char *s, const char *needle);
unsigned char u_lower(unsigned char c);
unsigned char u_upper(unsigned char c);
unsigned char u_ascii_to_petscii(unsigned char c);
unsigned char u_petscii_to_ascii(unsigned char c);
unsigned char u_isprint(unsigned char c);
unsigned char u_isdigit(unsigned char c);
unsigned char u_isalpha(unsigned char c);
unsigned char u_isalnum(unsigned char c);
unsigned char u_isspace(unsigned char c);
void u_itoa(unsigned int v, char *out);
unsigned int u_atoi(const char *s);

#endif
