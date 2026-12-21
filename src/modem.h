#ifndef LYNX64_MODEM_H
#define LYNX64_MODEM_H

/* Result codes from modem_wait_result / modem_dial */
#define MODEM_TIMEOUT    0
#define MODEM_OK         1
#define MODEM_CONNECT    2
#define MODEM_NOCARRIER  3
#define MODEM_ERROR      4
#define MODEM_BUSY       5

/* Baud selection indices matching the UP9600 driver timer table. */
#define MODEM_BAUD_300   0
#define MODEM_BAUD_1200  1
#define MODEM_BAUD_2400  2
#define MODEM_BAUD_4800  3
#define MODEM_BAUD_9600  4

unsigned int jiffies(void);
void delay_ticks(unsigned int ticks);

#ifndef LYNX64_ACIA
void modem_set_baud(unsigned char index);
#endif
unsigned char modem_start(void);
void modem_stop(void);
int modem_getc(void);
void modem_puts(const char *s);
void modem_flush(void);
unsigned char modem_wait_result(unsigned int ticks);
unsigned char modem_dial(const char *host, const char *port);
void modem_finish(void);

unsigned char kbd_get(void);
void kbd_reset(void);   /* flush type-ahead + lock SHIFT+C= charset switch */

#endif
