#include "url.h"
#include "util.h"

unsigned char url_prepare_input(const char *in, char *out, unsigned char max)
{
    const char *p = in;
    const char *q;
    unsigned char has_scheme = 0;
    unsigned char i;

    while (*p == ' ' || *p == '\t')
        ++p;
    if (*p == 0)
        return 0;

    for (q = p; *q != 0; ++q) {
        if (*q == ':') {
            has_scheme = 1;
            break;
        }
        if (*q == '/' || *q == '?' || *q == '#')
            break;
    }

    out[0] = 0;
    if (has_scheme) {
        u_strcpy(out, p, max);
    } else if (p[0] == '/' && p[1] == '/') {
        u_strcpy(out, "http:", max);
        u_strcat(out, p, max);
    } else {
        u_strcpy(out, "http://", max);
        u_strcat(out, p, max);
    }

    /* trim trailing whitespace */
    i = u_strlen(out);
    while (i > 0 && (out[i - 1] == ' ' || out[i - 1] == '\t'))
        out[--i] = 0;
    return (out[0] != 0) ? 1 : 0;
}

unsigned char url_parse(const char *url, char *host, unsigned char host_max,
                        char *port, unsigned char port_max,
                        char *path, unsigned char path_max)
{
    const char *p;
    unsigned char i;

    if (!u_starts_ci(url, "http://"))
        return 0;
    p = url + 7;
    if (*p == 0)
        return 0;

    i = 0;
    while (*p != 0 && *p != ':' && *p != '/' && *p != '?' && *p != '#') {
        if (i + 1 >= host_max)
            return 0;
        host[i++] = *p++;
    }
    host[i] = 0;
    if (i == 0)
        return 0;

    i = 0;
    if (*p == ':') {
        ++p;
        while (*p >= '0' && *p <= '9') {
            if (i + 1 < port_max)
                port[i++] = *p;
            ++p;
        }
    }
    port[i] = 0;
    if (i == 0)
        u_strcpy(port, "80", port_max);

    i = 0;
    if (*p == 0 || *p == '#') {
        path[0] = '/';
        path[1] = 0;
        return 1;
    }
    if (*p == '?') {
        if (i + 1 >= path_max)
            return 0;
        path[i++] = '/';
    }
    while (*p != 0 && *p != '#') {
        if (i + 1 >= path_max)
            return 0;
        path[i++] = *p++;
    }
    path[i] = 0;
    return 1;
}

/* copy src[from..to) into dst, return new length or 0 on overflow */
static unsigned char copy_range(char *dst, const char *src,
                                unsigned char from, unsigned char to,
                                unsigned char max)
{
    unsigned char n = 0;
    while (from < to) {
        if (n + 1 >= max)
            return 0;
        dst[n++] = src[from++];
    }
    dst[n] = 0;
    return n;
}

unsigned char url_resolve(const char *base, const char *href,
                          char *out, unsigned char max)
{
    const char *p;
    unsigned char i, auth_end, dir_end, n;

    /* skip leading spaces in href */
    while (*href == ' ' || *href == '\t')
        ++href;

    if (*href == 0 || *href == '#') {
        u_strcpy(out, base, max);
        return 1;
    }
    if (u_starts_ci(href, "http://") || u_starts_ci(href, "https://")) {
        if (u_strlen(href) + 1 > max)
            return 0;
        u_strcpy(out, href, max);
        return 1;
    }
    if (href[0] == '/' && href[1] == '/') {
        u_strcpy(out, "http:", max);
        u_strcat(out, href, max);
        return (u_strlen(out) < max) ? 1 : 0;
    }
    /* reject other schemes (mailto:, ftp:, javascript:, ...) */
    for (p = href; *p != 0; ++p) {
        if (*p == ':')
            return 0;
        if (*p == '/' || *p == '?' || *p == '#')
            break;
    }
    if (!u_starts_ci(base, "http://")) {
        u_strcpy(out, href, max);
        return 1;
    }

    auth_end = 7;
    while (base[auth_end] != 0 && base[auth_end] != '/' &&
           base[auth_end] != '?' && base[auth_end] != '#')
        ++auth_end;

    if (href[0] == '/') {
        n = copy_range(out, base, 0, auth_end, max);
        if (n == 0 && max > 1)
            return 0;
        u_strcat(out, href, max);
        return (u_strlen(out) + 1 <= max) ? 1 : 0;
    }

    if (href[0] == '?') {
        i = auth_end;
        while (base[i] != 0 && base[i] != '?' && base[i] != '#')
            ++i;
        n = copy_range(out, base, 0, i, max);
        if (n == 0 && max > 1)
            return 0;
        u_strcat(out, href, max);
        return (u_strlen(out) + 1 <= max) ? 1 : 0;
    }

    dir_end = auth_end;
    if (base[auth_end] == '/') {
        i = auth_end;
        while (base[i] != 0 && base[i] != '?' && base[i] != '#') {
            if (base[i] == '/')
                dir_end = i;
            ++i;
        }
    }
    /* copy up to and including the directory slash */
    n = copy_range(out, base, 0, (unsigned char)(dir_end + 1), max);
    if (n == 0 && max > 1)
        return 0;
    u_strcat(out, href, max);
    return (u_strlen(out) + 1 <= max) ? 1 : 0;
}
