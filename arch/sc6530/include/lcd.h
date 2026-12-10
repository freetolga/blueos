#pragma once
#include <stdint.h>
#include "arch.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#define LCDC_BASE ((lcdc_base_t*)0x20d00000)
typedef struct {
    uint8_t *fb;
    unsigned w;
    unsigned h;
    unsigned cx;
    unsigned cy;
    uint16_t fg;
    uint16_t bg;
} lcd_con_t;
extern void lcd_appinit(void) ;
extern void framebuf_alloc(void) ;
extern void fill_rect_rgb565(unsigned x0, unsigned y0, unsigned rw, unsigned rh, uint16_t color) ;
extern void invert_rect_rgb565(unsigned x0, unsigned y0, unsigned rw, unsigned rh) ;
extern void lcd_con_clear(void) ;
extern void lcd_con_init(uint8_t *fb, unsigned w, unsigned h, uint16_t fg, uint16_t bg) ;
extern void lcd_con_scroll(void) ;
extern void lcd_con_newline(void) ;
extern void lcd_putc(char ch) ;
extern void lcd_key_preview(char ch) ;
__attribute__((format(printf, 1, 2)))
extern int lcd_printf(const char *fmt, ...) ;
extern void lcd_system_init(void) ;
extern volatile SemaphoreHandle_t keypad_mutex;
extern volatile SemaphoreHandle_t lcd_mutex;
extern void lcd_backspace(void);
extern volatile void *framebuf_mem;
extern volatile uint16_t *framebuf;
extern volatile lcd_con_t con;
extern const uint8_t _font_psf_start[];
extern const uint8_t _font_psf_end[];
unsigned lcd_font_w(void);
unsigned lcd_font_h(void);

#define FONT_ADVANCE_X (lcd_font_w())
#define FONT_GLYPH_H   (lcd_font_h())
void lcd_irq_init(TaskHandle_t refresh_task);
void lcd_mark_dirty(void);
void lcd_done_from_isr(BaseType_t *pxHigherPriorityTaskWoken);
void lcd_wait_done_irq(void);
