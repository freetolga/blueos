#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "syscode.h"
#include "cozette-latin.h"
#include "usbio.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "js_repl.h"
int js_run_file(const char *path);

#define X(num, name) KEYPAD_##name = num,
enum { KEYPAD_ENUM(X) };
#undef X

#define DEL 0x7F
int cx_old;
int cy_old;


// the abc mode of all number keys
char key_1_abc[] = {',', '.', '?', '!', '\'', '\"', '-', '@', ';', '/', '_', '1', -1};
char key_2_abc[] = {'a', 'b', 'c', '2', -1};
char key_3_abc[] = {'d', 'e', 'f', '3', -1};
char key_4_abc[] = {'g', 'h', 'i', '4', -1};
char key_5_abc[] = {'j', 'k', 'l', '5', -1};
char key_6_abc[] = {'m', 'n', 'o', '6', -1};
char key_7_abc[] = {'p', 'q', 'r', 's', '7', -1};
char key_8_abc[] = {'t', 'u', 'v', '8', -1};
char key_9_abc[] = {'w', 'x', 'y', 'z', '9', -1};

typedef struct {
    uint8_t *fb;
    unsigned w;
    unsigned h;
    unsigned cx;
    unsigned cy;
    uint16_t fg;
    uint16_t bg;
} lcd_con_t;

static lcd_con_t con;
static SemaphoreHandle_t lcd_mutex = NULL;

volatile static void *framebuf_mem = NULL;
volatile static uint16_t *framebuf = NULL;

void lcd_appinit(void) {
    struct sys_display *disp = &sys_data.display;
    int w = disp->w1, h = disp->h1;
    disp->w2 = w;
    disp->h2 = h;
}

static void framebuf_alloc(void) {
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

static void fill_rect_rgb565(unsigned x0, unsigned y0, unsigned rw, unsigned rh, uint16_t color) {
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

static void lcd_con_scroll(void) {
    unsigned line_h = COZETTE_GLYPH_H;
    if (con.h <= line_h) {
        lcd_con_clear();
        return;
    }
    size_t row_bytes = (size_t)con.w * 2;
    memmove(con.fb, con.fb + row_bytes * line_h, row_bytes * (con.h - line_h));
    fill_rect_rgb565(0, con.h - line_h, con.w, line_h, con.bg);
    con.cy = con.h - line_h;
}

static void lcd_con_newline(void) {
    con.cx = 0;
    if (con.cy + COZETTE_GLYPH_H > con.h) {
        lcd_con_scroll();
    }
    con.cy += COZETTE_GLYPH_H;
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
        unsigned tab_w = COZETTE_ADVANCE_X * 4;
        con.cx = (con.cx / tab_w + 1) * tab_w;
        if (con.cx + COZETTE_ADVANCE_X > con.w)
            lcd_con_newline();
        return;
    }

    if (con.cx + COZETTE_ADVANCE_X > con.w) {
        lcd_con_newline();
    }

    if (c < COZETTE_FIRST_CHAR || c > COZETTE_LAST_CHAR) {
        c = '?';
    }

    const uint8_t *glyph = cozette_latin[c - COZETTE_FIRST_CHAR];
    for (unsigned row = 0; row < COZETTE_GLYPH_H; row++) {
        uint8_t bits = glyph[row];
        for (unsigned col = 0; col < COZETTE_ADVANCE_X; col++) {
            uint16_t color = (bits & (0x80 >> col)) ? con.fg : con.bg;
            put_pixel_rgb565(con.fb, con.w, con.h, con.cx + col, con.cy + row, color);
        }
    }
    con.cx += COZETTE_ADVANCE_X;
}

void lcd_key_preview(char ch) {
    unsigned char c = (unsigned char)ch;

    if (c < COZETTE_FIRST_CHAR || c > COZETTE_LAST_CHAR) {
        c = '?';
    }

    const uint8_t *glyph = cozette_latin[c - COZETTE_FIRST_CHAR];
    for (unsigned row = 0; row < COZETTE_GLYPH_H; row++) {
        uint8_t bits = glyph[row];
        for (unsigned col = 0; col < COZETTE_ADVANCE_X; col++) {
            uint16_t color = (bits & (0x80 >> col)) ? con.bg : con.fg;
            put_pixel_rgb565(con.fb, con.w, con.h, con.cx + col, con.cy + row, color);
        }
    }
    sys_start_refresh();
    sys_wait_refresh();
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

    sys_start_refresh();
    sys_wait_refresh();

    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreGive(lcd_mutex);

    return len;
}

static void lcd_system_init(void) {
    struct sys_display *disp = &sys_data.display;
    unsigned w = disp->w2, h = disp->h2;

    if (!framebuf) {
        framebuf_alloc();
        sys_framebuffer(framebuf);
        sys_start();
        lcd_con_init((uint8_t *)framebuf, w, h, 0xFFFF, 0x0000);
    }
}

/* Gorev 1: Her 1 saniyede ekrana tick sayisini yazar */
static void vTaskHeartbeat(void *pvParameters) {
    (void)pvParameters;
    uint32_t count = 0;

    for (;;) {
        lcd_printf("[T1] tick=%lu cnt=%lu\n",
                   (unsigned long)xTaskGetTickCount(),
                   (unsigned long)count++);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void clean_input_box(char *input_box, int n) {
    for(int i = 0; i < n; i++) {
        input_box[i] = '\0';
    }
}

/* Gorev 2: Keypad olaylarini dinler (daha yuksek oncelikli) */
static void vTaskKeypad(void *pvParameters) {
    (void)pvParameters;
    int type, key, prev_key = 0, repeats = 0, n = 0, pending = 0;
    char input_box[128] = { '\0' };

    int wait_ticks = 0;

    char c = 0;
    for (;;) {
        type = sys_event(&key);
        if (type == EVENT_KEYDOWN && n < 127) {
            wait_ticks = 0;
            if (c != 0 && (key != prev_key || pending)) {
                 input_box[n] = c;
                 lcd_putc(c);
                 sys_start_refresh();
                 sys_wait_refresh();
                 sys_start_refresh();
                 sys_wait_refresh();
                 n+=1; 
                 repeats = 0; 
                 wait_ticks = 0; 
                 pending = 0;
            }
            switch (key) {
               case KEYPAD_1: c = key_1_abc[repeats]; if(key_1_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_2: c = key_2_abc[repeats]; if(key_2_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_3: c = key_3_abc[repeats]; if(key_3_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_4: c = key_4_abc[repeats]; if(key_4_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_5: c = key_5_abc[repeats]; if(key_5_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_6: c = key_6_abc[repeats]; if(key_6_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_7: c = key_7_abc[repeats]; if(key_7_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_8: c = key_8_abc[repeats]; if(key_8_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_9: c = key_9_abc[repeats]; if(key_9_abc[repeats+1] != -1) repeats++; else repeats = 0; break;
               case KEYPAD_RSOFT: c = '\n'; break;
               case KEYPAD_0: c = ' '; break;
               case KEYPAD_CENTER: lcd_putc('\n'); c = 0; lcd_printf("%s\n", input_box); clean_input_box(input_box, 128); n = 0; break;
            }
            prev_key = key;
            lcd_key_preview(c);
        } else {
            vTaskDelay(pdMS_TO_TICKS(20));
            wait_ticks += 1;
            if(wait_ticks >= 50) {pending = 1;}
        }
    }
}

static void start_freertos_demo(void) {
    lcd_system_init();
    lcd_printf("BlueOS v0.0.1\n");
    lcd_printf(">");

    lcd_mutex = xSemaphoreCreateMutex();

    xTaskCreate(vTaskKeypad,    "key", 512, NULL, tskIDLE_PRIORITY + 2, NULL);

    /* Preemptive scheduler baslar, normalde geri donmez */
    vTaskStartScheduler();

    /* Yetersiz heap varsa buraya duser */
    lcd_printf("Scheduler failed!\n");
    for (;;) {}
}
int repl_getc(void) {
    uint8_t ch;
    /* fpdoom usbio kullaniyorsan: */
    if (usb_read(&ch, 1, 1) > 0)
        return ch;
    return -1;
}

void repl_puts(char *s) {
    lcd_printf(s);
}
int main(int argc, char **argv) {
    int i;

    printf("argc = %i\n", argc);
    for (i = 0; i < argc; i++)
        printf("[%i] = %s\n", i, argv[i]);

    if (argc < 2) {
        static const char * const tab[] = { "fptest", "rtos", NULL };
        argv = (char **)tab;
        argc = sizeof(tab) / sizeof(*tab) - 1;
    }

    while (argc > 1) {
        js_run_file("main.js");
        if (!strcmp(argv[1], "rtos")) {
            start_freertos_demo();
            argc -= 1; argv += 1;
        } else if (!strcmp(argv[1], "js")) {
            js_repl_run();
            argc -= 1; argv += 1;
        } else {
            printf("unknown command (\"%s\")\n", argv[1]);
            return 1;
        }
    }
    return 0;
}

void keytrn_init(void) {
    uint8_t keymap[64];
    int i, flags = sys_getkeymap(keymap);
    (void)flags;

#define FILL_KEYTRN(j) \
    for (i = 0; i < 64; i++) { \
        sys_data.keytrn[j][i] = keymap[i] | j << 15; \
    }

    FILL_KEYTRN(0)
    FILL_KEYTRN(1)
#undef FILL_KEYTRN
}
