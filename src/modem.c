/*
 * Hayes modem driver for Lynx64.
 *
 * UP9600 builds use the custom user-port serial driver in up9600.s and
 * a manually selected startup baud rate matching the attached WiModem /
 * WiModem-compatible adapter (default 4800).
 *
 * Ultimate 64 builds use the C64 Ultimate's built-in emulated MOS 6551
 * ACIA through the driver in acia6551.s at fixed 9600 baud.  The
 * AT/HTTP command flow is shared.
 */
#include "config.h"
#include "modem.h"
#include "util.h"

#ifdef LYNX64_ACIA
extern unsigned char acia_start(void);
extern void acia_stop(void);
extern int acia_get(void);
extern void __fastcall__ acia_put(unsigned char c);
extern void acia_clear(void);
#define serial_stop  acia_stop
#define serial_get   acia_get
#define serial_put   acia_put
#define serial_clear acia_clear
#else
extern unsigned char __fastcall__ up9600_start(unsigned char baud_index);
extern void up9600_stop(void);
extern int up9600_get(void);
extern void __fastcall__ up9600_put(unsigned char c);
extern void up9600_clear(void);
#define serial_start up9600_start
#define serial_stop  up9600_stop
#define serial_get   up9600_get
#define serial_put   up9600_put
#define serial_clear up9600_clear
#endif

static unsigned char modem_open_flag = 0;
static char resp[80];
static unsigned char resp_len = 0;

#ifndef LYNX64_ACIA
static unsigned char modem_baud_index = DEFAULT_BAUD_INDEX;

void modem_set_baud(unsigned char index)
{
    if (index <= MODEM_BAUD_9600)
        modem_baud_index = index;
}
#endif

unsigned int jiffies(void)
{
    unsigned char lo, mid, mid2;
    do {
        mid = *(volatile unsigned char *)0x00A1;
        lo = *(volatile unsigned char *)0x00A2;
        mid2 = *(volatile unsigned char *)0x00A1;
    } while (mid != mid2);
    return (unsigned int)(((unsigned int)mid << 8) | lo);
}

void delay_ticks(unsigned int ticks)
{
    unsigned int start = jiffies();
    while ((unsigned int)(jiffies() - start) < ticks) {
        /* busy wait; driver IRQ keeps the 60 Hz jiffy clock running */
    }
}

int modem_getc(void)
{
    if (!modem_open_flag)
        return -1;
    return serial_get();
}

void modem_puts(const char *s)
{
    while (*s != 0) {
        serial_put(u_petscii_to_ascii((unsigned char)*s));
        ++s;
    }
}

void modem_flush(void)
{
    while (modem_getc() >= 0) {
        /* discard */
    }
}


static unsigned char match_result(void)
{
    if (u_contains_ci(resp, "NO CARRIER"))
        return MODEM_NOCARRIER;
    if (u_contains_ci(resp, "BUSY"))
        return MODEM_BUSY;
    if (u_contains_ci(resp, "CONNECT"))
        return MODEM_CONNECT;
    if (u_contains_ci(resp, "ERROR"))
        return MODEM_ERROR;
    if (u_contains_ci(resp, "OK"))
        return MODEM_OK;
    return MODEM_TIMEOUT;
}

unsigned char modem_wait_result(unsigned int ticks)
{
    unsigned int start = jiffies();
    int c;
    unsigned char r;
    unsigned char i;

    resp_len = 0;
    resp[0] = 0;
    while ((unsigned int)(jiffies() - start) < ticks) {
        c = modem_getc();
        if (c < 0)
            continue;
        c = u_ascii_to_petscii((unsigned char)c);
        if (c == '\015' || c == '\012')
            c = ' ';
        if (resp_len >= sizeof(resp) - 2) {
            for (i = 0; i < 48; ++i)
                resp[i] = resp[resp_len - 48 + i];
            resp_len = 48;
        }
        resp[resp_len++] = (char)c;
        resp[resp_len] = 0;
        r = match_result();
        if (r != MODEM_TIMEOUT)
            return r;
    }
    return MODEM_TIMEOUT;
}

static unsigned char at_ok(const char *cmd, unsigned int ticks)
{
    modem_flush();
    modem_puts(cmd);
    return (modem_wait_result(ticks) == MODEM_OK) ? 1 : 0;
}

unsigned char modem_start(void)
{
    if (modem_open_flag)
        return 1;

#ifdef LYNX64_ACIA
    if (!acia_start()) {
#else
    if (!serial_start(modem_baud_index)) {
#endif
        /* Serial interface not detected (or wrong wiring). */
        return 0;
    }
    modem_open_flag = 1;
    serial_clear();

    /* Let the line settle, then send CRs and probe with AT. */
    delay_ticks(20);
    modem_puts("\015\015");
    delay_ticks(15);
    modem_flush();
    modem_puts("AT\015");
    if (modem_wait_result(150) != MODEM_OK) {
        /* One retry helps immediately after the interface starts. */
        modem_flush();
        delay_ticks(10);
        modem_puts("AT\015");
        if (modem_wait_result(150) != MODEM_OK) {
            serial_stop();
            modem_open_flag = 0;
            return 0;
        }
    }
    serial_clear();
    (void)at_ok("ATE0\015", 120);
    return 1;
}

void modem_stop(void)
{
    if (modem_open_flag) {
        serial_stop();
        modem_open_flag = 0;
    }
}

unsigned char modem_dial(const char *host, const char *port)
{
    char cmd[112];
    unsigned char r;

    u_strcpy(cmd, "ATDT ", sizeof(cmd));
    u_strcat(cmd, host, sizeof(cmd));
    u_strcat(cmd, ":", sizeof(cmd));
    u_strcat(cmd, port, sizeof(cmd));
    u_strcat(cmd, "\015", sizeof(cmd));

    modem_flush();
    modem_puts(cmd);
    r = modem_wait_result(1500);   /* up to ~25 s to connect */
    delay_ticks(8);
    modem_flush();                  /* drop the rest of the CONNECT line */
    return r;
}

/* Return to command mode after a data session. */
void modem_finish(void)
{
    unsigned int start = jiffies();
    int c;
    unsigned char i;
    unsigned char state = 0; /* 1 = saw NO CARRIER */

    resp_len = 0;
    resp[0] = 0;
    while ((unsigned int)(jiffies() - start) < 150) {
        c = modem_getc();
        if (c >= 0) {
            if (resp_len >= sizeof(resp) - 2) {
                for (i = 0; i < 48; ++i)
                    resp[i] = resp[resp_len - 48 + i];
                resp_len = 48;
            }
            c = u_ascii_to_petscii((unsigned char)c);
            if (c == '\015' || c == '\012')
                c = ' ';
            resp[resp_len++] = (char)c;
            resp[resp_len] = 0;
            if (u_contains_ci(resp, "NO CARRIER")) {
                state = 1;
                break;
            }
        }
    }
    if (state == 1) {
        modem_flush();
        return;
    }

    /* Remote did not drop the line: escape to command mode and hang up. */
    modem_puts("+++");
    delay_ticks(80);
    modem_flush();
    modem_puts("ATH\015");
    modem_wait_result(180);
    modem_flush();
}
