#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

volatile SemaphoreHandle_t lcd_mutex;
volatile SemaphoreHandle_t keypad_mutex;
volatile SemaphoreHandle_t input_read_mutex;
volatile SemaphoreHandle_t input_write_mutex;
volatile SemaphoreHandle_t output_write_mutex;

void blue_semaphore_init(void) {
    lcd_mutex = xSemaphoreCreateMutex();
    keypad_mutex = xSemaphoreCreateMutex();
    input_read_mutex = xSemaphoreCreateMutex();
    input_write_mutex = xSemaphoreCreateMutex();
    output_write_mutex = xSemaphoreCreateMutex();
}
