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

extern const uint8_t _font_psf_start[];
extern const uint8_t _font_psf_end[];

typedef struct {
    const uint8_t *glyphs;
    uint32_t glyph_count;
    uint32_t charsize;
    uint32_t width;
    uint32_t height;
    uint32_t advance_x;
} psf_font_t;

volatile void *framebuf_mem;
volatile uint16_t *framebuf;
volatile lcd_con_t con;
volatile SemaphoreHandle_t lcd_mutex = NULL;

static psf_font_t g_font;
static TaskHandle_t g_refresh_task = NULL;
static SemaphoreHandle_t g_lcd_done_sem = NULL;

void lcd_irq_init(TaskHandle_t refresh_task) {
    g_refresh_task = refresh_task;
    if (!g_lcd_done_sem) {
        g_lcd_done_sem = xSemaphoreCreateBinary();
    }
}

void lcd_mark_dirty(void) {
    if (g_refresh_task != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        xTaskNotifyGive(g_refresh_task);
    }
}

/* SC6530 LCDC transfer-done IRQ handler icinden cagrilir */
void lcd_done_from_isr(BaseType_t *pxHigherPriorityTaskWoken) {
    if (g_lcd_done_sem != NULL) {
        xSemaphoreGiveFromISR(g_lcd_done_sem, pxHigherPriorityTaskWoken);
    }
}

void lcd_wait_done_irq(void) {
    if (g_lcd_done_sem != NULL) {
        xSemaphoreTake(g_lcd_done_sem, pdMS_TO_TICKS(50));
    }
}

static uint32_t read_le32(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static int font_init_psf(psf_font_t *f) {
    const uint8_t *p = _font_psf_start;
    size_t sz = (size_t)(_font_psf_end - _font_psf_start);
    if (!p || sz < 4)
        return -1;

    if (p[0] == 0x36 && p[1] == 0x04) {
        uint8_t mode = p[2];
        uint8_t charsize = p[3];
        uint32_t count = (mode & 0x01u) ? 512u : 256u;
        if (charsize == 0 || sz < 4u + (size_t)count * charsize)
            return -1;
        f->glyphs = p + 4;
        f->glyph_count = count;
        f->charsize = charsize;
        f->width = 8;
        f->height = charsize;
        f->advance_x = 6;
        return 0;
    }

    if (sz >= 32 && read_le32(p) == 0x864ab572u) {
        uint32_t headersize = read_le32(p + 8);
        uint32_t count      = read_le32(p + 16);
        uint32_t charsize   = read_le32(p + 20);
        uint32_t height     = read_le32(p + 24);
        uint32_t width      = read_le32(p + 28);
        if (charsize == 0 || height == 0 || width == 0 ||
            sz < (size_t)headersize + (size_t)count * charsize)
            return -1;
        f->glyphs = p + headersize;
        f->glyph_count = count;
        f->charsize = charsize;
        f->width = width;
        f->height = height;
        f->advance_x = (width >= 6) ? 6u : (width + 1u);
        return 0;
    }

    return -1;
}

static const uint8_t *font_glyph(unsigned char ch) {
    if (!g_font.glyphs || g_font.glyph_count == 0)
        return NULL;

    uint32_t idx = (ch < g_font.glyph_count) ? (uint32_t)ch : (uint32_t)'?';
    if (idx >= g_font.glyph_count)
        idx = 0;

    return g_font.glyphs + ((size_t)idx * g_font.charsize);
}

unsigned lcd_font_w(void) {
    return g_font.advance_x ? g_font.advance_x : 6u;
}

unsigned lcd_font_h(void) {
    return g_font.height ? g_font.height : 8u;
}

void lcd_appinit(void) {
    struct sys_display *disp = &sys_data.display;
    disp->w2 = disp->w1;
    disp->h2 = disp->h1;
}

void framebuf_alloc(void) {
    struct sys_display *disp = &sys_data.display;
    size_t size = (size_t)disp->w2 * disp->h2;
    uint8_t *p = malloc(size * 2 + 31);
    framebuf_mem = p;
    p += -(intptr_t)p & 31;
    framebuf = (void *)p;
}

static inline void put_pixel_rgb565(uint8_t *fb, unsigned w, unsigned h,
                                    unsigned x, unsigned y, uint16_t color) {
    if (!fb || x >= w || y >= h)
        return;
    size_t off = ((size_t)y * w + x) * 2;
    fb[off]     = (uint8_t)(color & 0xFF);
    fb[off + 1] = (uint8_t)(color >> 8);
}

void fill_rect_rgb565(unsigned x0, unsigned y0, unsigned rw, unsigned rh, uint16_t color) {
    if (!con.fb)
        return;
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
    if (!con.fb)
        return;
    for (unsigned y = y0; y < y0 + rh && y < con.h; y++) {
        size_t off = ((size_t)y * con.w + x0) * 2;
        for (unsigned x = x0; x < x0 + rw && x < con.w; x++) {
            con.fb[off]     = (uint8_t)(~con.fb[off]);
            con.fb[off + 1] = (uint8_t)(~con.fb[off + 1]);
            off += 2;
        }
    }
}

void lcd_con_clear(void) {
    fill_rect_rgb565(0, 0, con.w, con.h, con.bg);
    con.cx = 0;
    con.cy = 0;
    lcd_mark_dirty();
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
    unsigned line_h = lcd_font_h();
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
    unsigned line_h = lcd_font_h();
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

static void draw_glyph_cell(unsigned x, unsigned y, char ch, uint16_t fg, uint16_t bg) {
    unsigned adv_x = lcd_font_w();
    unsigned gh    = lcd_font_h();
    const uint8_t *glyph = font_glyph((unsigned char)ch);

    for (unsigned row = 0; row < gh; row++) {
        uint8_t bits = glyph ? glyph[row] : 0;
        for (unsigned col = 0; col < adv_x; col++) {
            uint16_t color = (col < 8 && (bits & (0x80u >> col))) ? fg : bg;
            put_pixel_rgb565(con.fb, con.w, con.h, x + col, y + row, color);
        }
    }
}

void lcd_putc(char ch) {
    unsigned char c = (unsigned char)ch;
    unsigned adv_x = lcd_font_w();

    if (c == '\r') {
        con.cx = 0;
        return;
    }
    if (c == '\n') {
        lcd_con_newline();
        return;
    }
    if (c == '\t') {
        unsigned tab_w = adv_x * 4;
        con.cx = (con.cx / tab_w + 1) * tab_w;
        if (con.cx + adv_x > con.w)
            lcd_con_newline();
        return;
    }

    if (con.cx + adv_x > con.w) {
        lcd_con_newline();
    }

    draw_glyph_cell(con.cx, con.cy, (char)c, con.fg, con.bg);
    con.cx += adv_x;
}

void lcd_key_preview(char ch) {
    if (con.cx + lcd_font_w() > con.w) {
        lcd_con_newline();
    }
    draw_glyph_cell(con.cx, con.cy, ch, con.bg, con.fg);
    lcd_mark_dirty();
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

    lcd_mark_dirty();
    return len;
}

void lcd_system_init(void) {
    struct sys_display *disp = &sys_data.display;
    unsigned w = disp->w2, h = disp->h2;

    if (font_init_psf(&g_font) != 0) {
        _debug_msg("lcd: Spleentt PSF parse failed");
    }

    if (!framebuf) {
        framebuf_alloc();
        sys_framebuffer(framebuf);
        sys_start();
        lcd_con_init((uint8_t *)framebuf, w, h, 0xFFFF, 0x0000);
    }
}
