#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
extern volatile uint16_t gpio_data[16];
extern volatile char input_box[256];
extern volatile char output_box[256];
extern volatile uint8_t input_read_pos, input_write_pos;
extern volatile bool input_ready;
extern volatile uint8_t output_read_posoutput_write_pos;
extern volatile SemaphoreHandle_t input_read_mutex;
extern volatile SemaphoreHandle_t input_write_mutex;
extern volatile SemaphoreHandle_t output_write_mutex;

bool js_native_is_app_active(void);
void js_native_push_key(char c);
