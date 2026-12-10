#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <errno.h>

#define UART0_TX_REG (*(volatile uint32_t *)0x84000000u)
#define HEAP_ALIGN(x) (((x) + 7u) & ~(uintptr_t)7u)

extern char __heap_start[];
extern char __heap_end[];

static uintptr_t heap_ptr = 0;
static int g_errno = 0;

int *__errno(void) {
    return &g_errno;
}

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
    uintptr_t start = HEAP_ALIGN((uintptr_t)__heap_start);
    uintptr_t end   = (uintptr_t)__heap_end & ~(uintptr_t)7u;

    if (heap_ptr == 0) {
        heap_ptr = start;
    }

    if (incr == 0) {
        return (void *)heap_ptr;
    }

    uintptr_t prev = heap_ptr;

    if (incr > 0) {
        size_t uincr = (size_t)incr;
        if (uincr > (end - prev)) {
            errno = ENOMEM;
            return (void *)-1;
        }
        heap_ptr = prev + uincr;
    } else {
        size_t udec = (size_t)(-(incr + 1)) + 1u;
        if (udec > (prev - start)) {
            errno = ENOMEM;
            return (void *)-1;
        }
        heap_ptr = prev - udec;
    }

    return (void *)prev;
}

void _debug_msg(const char *msg) {
    while (*msg) {
        UART0_TX_REG = (uint8_t)*msg++;
    }
    UART0_TX_REG = '\n';
}


double jerry_port_get_local_time_zone_adjustment(double unix_ms, bool is_utc) {
    (void)unix_ms;
    (void)is_utc;
    return 0.0;
}

double jerry_port_get_current_time(void) {
    return 0.0; /* istersen (double)xTaskGetTickCount() * portTICK_PERIOD_MS */
}
