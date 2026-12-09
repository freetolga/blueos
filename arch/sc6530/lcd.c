#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include "arch.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "lcd.h"

volatile void *framebuf_mem;
volatile uint16_t *framebuf;
volatile lcd_con_t con;
volatile SemaphoreHandle_t lcd_mutex;

void lcd_appinit(void) {
    struct sys_display *disp = &sys_data.display;
    int w = disp->w1, h = disp->h1;
    disp->w2 = w;
    disp->h2 = h;
}

void framebuf_alloc(void) {
    struct sys_display *disp = &sys_data.display;
    int w = disp->w2, h = disp->h2;
    size_t size = (size_t)w * h;
    uint8_t *p;
    framebuf_mem = p = malloc(size * 2 + 31);
    p += -(intptr_t)p & 31;
    framebuf = (void *)p;
}

static inline void put_pixel_rgb565(uint8_t *fb, unsigned w, unsigned h,
                                    unsigned x, unsigned y, uint16_t color) {
    if (x >= w || y >= h)
        return;
    size_t off = ((size_t)y * w + x) * 2;
    fb[off]     = (uint8_t)(color & 0xFF);
    fb[off + 1] = (uint8_t)(color >> 8);
}

void fill_rect_rgb565(unsigned x0, unsigned y0, unsigned rw, unsigned rh, uint16_t color) {
    uint8_t lo = (uint8_t)(color & 0xFF);
    uint8_t hi = (uint8_t)(color >> 8);
    for (unsigned y = y0; y < y0 + rh && y < con.h; y++) {
        size_t off = ((size_t)y * con.w + x0) * 2;
        for (unsigned x = x0; x < x0 + rw && x < con.w; x++) {
            con.fb[off++] = lo;
            con.fb[off++] = hi;
        }
    }
}

void invert_rect_rgb565(unsigned x0, unsigned y0, unsigned rw, unsigned rh) {
    for (unsigned y = y0; y < y0 + rh && y < con.h; y++) {
        size_t off = ((size_t)y * con.w + x0) * 2;
        uint8_t lo = (uint8_t)(con.fb[off] & 0xFF);
        uint8_t hi = (uint8_t)(con.fb[off] >> 8);
        for (unsigned x = x0; x < x0 + rw && x < con.w; x++) {
            con.fb[off++] = ~lo;
            con.fb[off++] = ~hi;
        }
    }
}
void lcd_con_clear(void) {
    fill_rect_rgb565(0, 0, con.w, con.h, con.bg);
    con.cx = 0;
    con.cy = 0;
}

void lcd_con_init(uint8_t *fb, unsigned w, unsigned h, uint16_t fg, uint16_t bg) {
    con.fb = fb;
    con.w  = w;
    con.h  = h;
    con.fg = fg;
    con.bg = bg;
    lcd_con_clear();
}

void lcd_con_scroll(void) {
    unsigned line_h = FONT_GLYPH_H;
    unsigned max_rows = con.h / line_h;
    if (max_rows <= 1) {
        lcd_con_clear();
        return;
    }
    unsigned used_h = max_rows * line_h;
    size_t row_bytes = (size_t)con.w * 2;
    memmove(con.fb, con.fb + row_bytes * line_h, row_bytes * (used_h - line_h));
    fill_rect_rgb565(0, used_h - line_h, con.w, line_h, con.bg);
    con.cy = (max_rows - 1) * line_h;
}

void lcd_con_newline(void) {
    unsigned line_h = FONT_GLYPH_H;
    unsigned max_rows = con.h / line_h;
    con.cx = 0;

    if (max_rows == 0) {
        con.cy = 0;
        return;
    }
    if (con.cy + line_h < max_rows * line_h) {
        con.cy += line_h;
    } else {
        lcd_con_scroll();
    }
}

void lcd_putc(char ch) {
    unsigned char c = (unsigned char)ch;

    if (c == '\r') {
        con.cx = 0;
        return;
    }
    if (c == '\n') {
        lcd_con_newline();
        return;
    }
    if (c == '\t') {
        unsigned tab_w = FONT_ADVANCE_X * 4;
        con.cx = (con.cx / tab_w + 1) * tab_w;
        if (con.cx + FONT_ADVANCE_X > con.w)
            lcd_con_newline();
        return;
    }

    if (con.cx + FONT_ADVANCE_X > con.w) {
        lcd_con_newline();
    }

    if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) {
        c = '?';
    }

    const uint8_t *glyph = cozette_latin[c - FONT_FIRST_CHAR];
    for (unsigned row = 0; row < FONT_GLYPH_H; row++) {
        uint8_t bits = glyph[row];
        for (unsigned col = 0; col < FONT_ADVANCE_X; col++) {
            uint16_t color = (bits & (0x80 >> col)) ? con.fg : con.bg;
            put_pixel_rgb565(con.fb, con.w, con.h, con.cx + col, con.cy + row, color);
        }
    }
    con.cx += FONT_ADVANCE_X;
}

void lcd_key_preview(char ch) {
    unsigned char c = (unsigned char)ch;

    if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) {
        c = '?';
    }

    const uint8_t *glyph = cozette_latin[c - FONT_FIRST_CHAR];
    for (unsigned row = 0; row < FONT_GLYPH_H; row++) {
        uint8_t bits = glyph[row];
        for (unsigned col = 0; col < FONT_ADVANCE_X; col++) {
            uint16_t color = (bits & (0x80 >> col)) ? con.bg : con.fg;
            put_pixel_rgb565(con.fb, con.w, con.h, con.cx + col, con.cy + row, color);
        }
    }
}

__attribute__((format(printf, 1, 2)))
int lcd_printf(const char *fmt, ...) {
    char buf[256];
    va_list ap;
    int len;

    va_start(ap, fmt);
    len = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (len < 0)
        return len;

    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreTake(lcd_mutex, portMAX_DELAY);

    for (int i = 0; buf[i] != '\0'; i++) {
        lcd_putc(buf[i]);
    }

    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreGive(lcd_mutex);

    return len;
}

void lcd_system_init(void) {
    struct sys_display *disp = &sys_data.display;
    unsigned w = disp->w2, h = disp->h2;

    if (!framebuf) {
        framebuf_alloc();
        sys_framebuffer(framebuf);
        sys_start();
        lcd_con_init((uint8_t *)framebuf, w, h, 0xFFFF, 0x0000);
    }
}
