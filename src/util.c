#include "util.h"

unsigned char u_strlen(const char *s)
{
    unsigned char n = 0;
    while (s[n] != 0)
        ++n;
    return n;
}

void u_strcpy(char *dst, const char *src, unsigned int max)
{
    unsigned char i = 0;
    if (max == 0)
        return;
    while (i + 1 < max && src[i] != 0) {
        dst[i] = src[i];
        ++i;
    }
    dst[i] = 0;
}

void u_strchar(char *dst, unsigned char c, unsigned int max)
{
    unsigned char n = u_strlen(dst);
    if (n + 1 < max) {
        dst[n] = (char)c;
        dst[n + 1] = 0;
    }
}

void u_strcat(char *dst, const char *src, unsigned int max)
{
    unsigned char n = u_strlen(dst);
    unsigned char i = 0;
    while (n + 1 < max && src[i] != 0) {
        dst[n++] = src[i++];
    }
    dst[n] = 0;
}

unsigned char u_streq(const char *a, const char *b)
{
    while (*a != 0 && *b != 0) {
        if (*a != *b)
            return 0;
        ++a;
        ++b;
    }
    return (*a == 0 && *b == 0) ? 1 : 0;
}

unsigned char u_streq_ci(const char *a, const char *b)
{
    while (*a != 0 && *b != 0) {
        if (u_lower((unsigned char)*a) != u_lower((unsigned char)*b))
            return 0;
        ++a;
        ++b;
    }
    return (*a == 0 && *b == 0) ? 1 : 0;
}

unsigned char u_lower(unsigned char c)
{
    /* cc65 targets use PETSCII: uppercase is $C1-$DA, lowercase $41-$5A. */
    if (c >= 'A' && c <= 'Z')
        return (unsigned char)(c & 0x7F);
    return c;
}

unsigned char u_upper(unsigned char c)
{
    if (c >= 'a' && c <= 'z')
        return (unsigned char)(c | 0x80);
    return c;
}

unsigned char u_ascii_to_petscii(unsigned char c)
{
    if (c >= 0x61 && c <= 0x7A)         /* a-z */
        return (unsigned char)(c - 0x20);
    if (c >= 0x41 && c <= 0x5A)         /* A-Z */
        return (unsigned char)(c + 0x80);
    switch (c) {
    case 0x5C: return 0xBF;             /* backslash */
    case 0x5F: return 0xA4;             /* underscore */
    case 0x60: return 0xAD;             /* grave accent */
    case 0x7B: return 0xB3;             /* { */
    case 0x7C: return 0xDD;             /* | */
    case 0x7D: return 0xAB;             /* } */
    case 0x7E: return 0xB1;             /* ~ */
    default:   return c;
    }
}

unsigned char u_petscii_to_ascii(unsigned char c)
{
    if (c >= 0x41 && c <= 0x5A)         /* PETSCII lowercase */
        return (unsigned char)(c + 0x20);
    if (c >= 0xC1 && c <= 0xDA)         /* PETSCII uppercase */
        return (unsigned char)(c - 0x80);
    switch (c) {
    case 0xBF: return 0x5C;
    case 0xA4: return 0x5F;
    case 0xAD: return 0x60;
    case 0xB3: return 0x7B;
    case 0xDD: return 0x7C;
    case 0xAB: return 0x7D;
    case 0xB1: return 0x7E;
    default:   return c;
    }
}

unsigned char u_isprint(unsigned char c)
{
    /* Printable PETSCII handled by the renderer (ASCII + uppercase). */
    if (c >= 0x20 && c <= 0x5F)
        return 1;
    if (c >= 0xA0 && c <= 0xDF)
        return 1;
    return 0;
}

unsigned char u_starts_ci(const char *s, const char *prefix)
{
    while (*prefix != 0) {
        if (*s == 0)
            return 0;
        if (u_lower((unsigned char)*s) != u_lower((unsigned char)*prefix))
            return 0;
        ++s;
        ++prefix;
    }
    return 1;
}

unsigned char u_contains_ci(const char *s, const char *needle)
{
    return (u_find_ci(s, needle) != 0) ? 1 : 0;
}

const char *u_find_ci(const char *s, const char *needle)
{
    unsigned char i, j;
    for (i = 0; s[i] != 0; ++i) {
        j = 0;
        while (needle[j] != 0) {
            if (s[i + j] == 0)
                return 0;
            if (u_lower((unsigned char)s[i + j]) !=
                u_lower((unsigned char)needle[j]))
                break;
            ++j;
        }
        if (needle[j] == 0)
            return &s[i];
    }
    return 0;
}

unsigned char u_isdigit(unsigned char c)
{
    return (c >= '0' && c <= '9') ? 1 : 0;
}

unsigned char u_isalpha(unsigned char c)
{
    c = u_lower(c);
    return (c >= 'a' && c <= 'z') ? 1 : 0;
}

unsigned char u_isalnum(unsigned char c)
{
    return (u_isalpha(c) || u_isdigit(c)) ? 1 : 0;
}

unsigned char u_isspace(unsigned char c)
{
    return (c == ' ' || c == '\t' || c == '\015' || c == '\012' ||
            c == '\f' || c == '\v') ? 1 : 0;
}

void u_itoa(unsigned int v, char *out)
{
    char tmp[6];
    unsigned char i = 0;
    unsigned char j = 0;
    if (v == 0) {
        out[0] = '0';
        out[1] = 0;
        return;
    }
    while (v > 0 && i < 5) {
        tmp[i++] = (char)('0' + (v % 10));
        v /= 10;
    }
    while (i > 0)
        out[j++] = tmp[--i];
    out[j] = 0;
}

unsigned int u_atoi(const char *s)
{
    unsigned int v = 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (unsigned int)(*s - '0');
        ++s;
    }
    return v;
}
