#ifndef __UART_H__
#define __UART_H__

#include "types.h"

void uart_init(void);
void uart_putc(char ch);
void uart_puts(char *s);
char uart_getc(void);
void uart_gets(char *s, uint8_t len);

#endif /* __UART_H__ */
