#ifndef LYNX64_URL_H
#define LYNX64_URL_H

/* Adds http:// if no scheme is present. */
unsigned char url_prepare_input(const char *in, char *out, unsigned char max);

/* Splits an http:// URL. Returns 1 on success, 0 if not an http URL. */
unsigned char url_parse(const char *url, char *host, unsigned char host_max,
                        char *port, unsigned char port_max,
                        char *path, unsigned char path_max);

/* Resolves href relative to base URL. Returns 1 on success. */
unsigned char url_resolve(const char *base, const char *href,
                          char *out, unsigned char max);

#endif
