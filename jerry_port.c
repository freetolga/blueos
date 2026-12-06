#include <stdint.h>
#include "jerryscript-port.h"

/* Kendi milisaniye sayacin (FreeRTOS varsa xTaskGetTickCount() * portTICK_PERIOD_MS) */
extern uint32_t sys_timer_ms(void);

void jerry_port_init(void) {
    /* Bos birakilabilir */
}

void jerry_port_fatal(jerry_fatal_code_t code) {
    (void)code;
    for (;;) {
        /* Hata durumunda burada dur */
    }
}

double jerry_port_current_time(void) {
    return (double)sys_timer_ms();
}

int32_t jerry_port_local_tza(double unix_ms) {
    (void)unix_ms;
    return 0; /* UTC+0; Turkiye (UTC+3) istersen 3 * 3600 * 1000 */
}

/* Math.random() icin basit 31-bit PRNG */
long lrand48(void) {
    static uint32_t state = 0x12345678u;
    state = state * 1103515245u + 12345u;
    return (long)((state >> 1) & 0x7fffffffu);
}

/* libgcc unwind icin */
void abort(void) {
    for (;;) {
    }
}
