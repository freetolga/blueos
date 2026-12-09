#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>

#define UART0_TX_REG (*(volatile uint32_t *)0x84000000u)

extern char __heap_start[];
extern char __heap_end[];

static char *heap_ptr = __heap_start;

static int uart_putc(char c, FILE *file) {
    (void)file;
    if (c == '\n') {
        UART0_TX_REG = '\r';
    }
    UART0_TX_REG = (uint8_t)c;
    return (unsigned char)c;
}

static FILE uart_stdio = FDEV_SETUP_STREAM(uart_putc, NULL, NULL, _FDEV_SETUP_WRITE);

FILE *const stdin  = &uart_stdio;
FILE *const stdout = &uart_stdio;
FILE *const stderr = &uart_stdio;

void *sbrk(ptrdiff_t incr) {
    char *prev = heap_ptr;
    char *next = heap_ptr + incr;

    if (next < __heap_start || next > __heap_end) {
        errno = ENOMEM;
        return (void *)-1;
    }

    heap_ptr = next;
    return prev;
}

void _debug_msg(const char *msg) {
    while (*msg) {
        UART0_TX_REG = (uint8_t)*msg++;
    }
    UART0_TX_REG = '\n';
}
