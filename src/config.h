/* Lynx64 configuration */
#ifndef LYNX64_CONFIG_H
#define LYNX64_CONFIG_H

/* Stock C64 40x25 VIC-II text screen. */
#define SCREEN_W        40
#define MAX_PAGE_LINES  128
#define MAX_TITLE       40

#define MAX_URLS        32
#define MAX_CONTROLS    32
#define MAX_FIELDS      8
#define MAX_FORMS       4
#define FIELD_NAME_MAX  12
#define FIELD_VALUE_MAX 40
#define TEXT_BOX_WIDTH  24
#define MAX_URL         96
#define URL_ARENA_SIZE  1664
#define MAX_HISTORY     8

/* Number of compact linked-cell runs stored per rendered line. */
#define PAGE_RUNS       4

/* Default modem baud rate; the startup screen lets the user pick another
   rate to match the attached UP9600 adapter/hardware. */
#ifndef MODEM_BAUD
#define MODEM_BAUD      4800
#endif

#if MODEM_BAUD == 300
#define DEFAULT_BAUD_INDEX 0
#elif MODEM_BAUD == 1200
#define DEFAULT_BAUD_INDEX 1
#elif MODEM_BAUD == 2400
#define DEFAULT_BAUD_INDEX 2
#elif MODEM_BAUD == 4800
#define DEFAULT_BAUD_INDEX 3
#elif MODEM_BAUD == 9600
#define DEFAULT_BAUD_INDEX 4
#else
#error "MODEM_BAUD must be 300, 1200, 2400, 4800 or 9600"
#endif

/* Rows on the 25-row screen */
#define ROW_HEADER      0
#define ROW_CONTENT     1
#define CONTENT_ROWS    21
#define ROW_LINK        22
#define ROW_MSG         23
#define ROW_KEYS        24

#endif
