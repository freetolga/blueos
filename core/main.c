#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arch.h"
#include "lcd.h"
#include "cozette-latin.h"
#include "plot.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "js_native_api.h"

#include "js_repl.h"
int js_run_file(const char *path);

volatile uint16_t gpio_data[16];
volatile char input_box[256] = { '\0' };
volatile char output_box[256] = { '\0' };
volatile uint8_t input_read_pos = 0, input_write_pos = 0;
volatile bool input_ready = false;
volatile uint8_t output_read_pos = 0, output_write_pos = 0;
volatile SemaphoreHandle_t input_read_mutex = NULL;
volatile SemaphoreHandle_t input_write_mutex = NULL;
volatile SemaphoreHandle_t output_write_mutex = NULL;


int repl_getc(void) {
    while (input_read_pos == input_write_pos || !input_ready) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    char c = input_box[input_read_pos++];
    if (input_read_pos == input_write_pos)
        input_ready = false;
    return (unsigned char)c;
}

void repl_puts(char *s) {
    if (output_write_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) xSemaphoreTake(output_write_mutex, portMAX_DELAY);
    int len = strlen(s);
    for (uint8_t i = output_write_pos; i < len; ++i) {
        output_box[i] = s[i];
    }
    output_write_pos += len;
    lcd_printf("%s", s);
    if (output_write_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) xSemaphoreGive(output_write_mutex);
}

void repl_putc(char c) {
    if (output_write_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) xSemaphoreTake(output_write_mutex, portMAX_DELAY);
    output_box[output_write_pos] = c;
    output_write_pos += 1;
    lcd_putc(c);
    if (output_write_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) xSemaphoreGive(output_write_mutex);
}

static void vTaskRepl(void *pvParameters) {
    (void)pvParameters;
    js_repl_run();
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    input_read_mutex = xSemaphoreCreateMutex();
    input_write_mutex = xSemaphoreCreateMutex();
    output_write_mutex = xSemaphoreCreateMutex();

    arch_init();
    xTaskCreate(vTaskRepl,    "repl",  1024, NULL, tskIDLE_PRIORITY, NULL);
    plot_init((uint8_t *)framebuf, 128, 160);
    /* Preemptive scheduler baslar, normalde geri donmez */
    vTaskStartScheduler();
}


