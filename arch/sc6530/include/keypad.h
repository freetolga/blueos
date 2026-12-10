#pragma once
#include "FreeRTOS.h"
#include "semphr.h"
#include <stdint.h>
#include <stdbool.h>

#define KEYPAD_BASE ((keypad_base_t*)0x87000000)

typedef volatile struct {
	uint32_t ctrl, int_en, int_raw, int_mask;
	uint32_t int_clr, dummy_14, polarity, debounce;
	uint32_t long_key, sleep_cnt, clk_divide, key_status;
	uint32_t sleep_stat, dbg_stat1, dbg_stat2;
} keypad_base_t;

/* from assembly code */ 
int sys_getkeymap(uint8_t *dest);

int sys_event(int *rkey);

enum {
	EVENT_KEYDOWN, EVENT_KEYUP, EVENT_END, EVENT_QUIT
};

void keytrn_init(void);
void input_submit(char c);
char key_wraparound(const char *key_chars, int *repeats, int sym_size);


#define KEYPAD_ENUM(M) \
	M(0x01, DIAL) \
	M(0x04, UP) M(0x05, DOWN) M(0x06, LEFT) M(0x07, RIGHT) \
	M(0x08, LSOFT) M(0x09, RSOFT) M(0x0d, CENTER) \
	M(0x0e, CAMERA) M(0x1d, EXT_1D) M(0x1f, EXT_1F) \
	M(0x21, EXT_21) M(0x23, HASH) M(0x24, VOLUP) M(0x25, VOLDOWN) \
	M(0x29, EXT_29) M(0x2a, STAR) M(0x2b, PLUS) \
	M(0x2c, EXT_2C) M(0x2d, MINUS) M(0x2f, EXT_2F) \
	M(0x30, 0) M(0x31, 1) M(0x32, 2) M(0x33, 3) M(0x34, 4) \
	M(0x35, 5) M(0x36, 6) M(0x37, 7) M(0x38, 8) M(0x39, 9)

#define X(num, name) KEYPAD_##name = num,
enum { KEYPAD_ENUM(X) };
#undef X

/* freeRTOS tasks */
void vTaskKeypad(void *pvParameters);
void keypad_irq_init(void);
void keypad_irq_push_from_isr(int type, int key, BaseType_t *pxHigherPriorityTaskWoken);
extern volatile xSemaphoreHandle input_ready_sem;

