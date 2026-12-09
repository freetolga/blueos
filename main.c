#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "syscode.h"
#include "cozette-latin.h"
#include "plot.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "js_repl.h"
#include "usb_shell.h"
#include "usbio.h"
int js_run_file(const char *path);
void usb_irq_enable(void);

#define X(num, name) KEYPAD_##name = num,
enum { KEYPAD_ENUM(X) };
#undef X

#define DEL 0x7F
#define MOD_SHIFT (1u << 0) /* # tusu: buyuk harf */
#define MOD_SYM   (1u << 1) /* * tusu: JS sembolleri */

int cx_old;
int cy_old;

// the abc mode of all number keys
char key_1_abc[] = {',', '.', '?', '!', '\'', '\"', '-', '@', ';', '/', '_', '1'};
char key_2_abc[] = {'a', 'b', 'c', '2'};
char key_3_abc[] = {'d', 'e', 'f', '3'};
char key_4_abc[] = {'g', 'h', 'i', '4'};
char key_5_abc[] = {'j', 'k', 'l', '5'};
char key_6_abc[] = {'m', 'n', 'o', '6'};
char key_7_abc[] = {'p', 'q', 'r', 's', '7'};
char key_8_abc[] = {'t', 'u', 'v', '8'};
char key_9_abc[] = {'w', 'x', 'y', 'z', '9'};

// the JS symbol mode of all number keys
static const char key_1_sym[] = {'(', ')', '{', '}'};
static const char key_2_sym[] = {'[', ']', '<', '>'};
static const char key_3_sym[] = {'=', '+', '-', '*'};
static const char key_4_sym[] = {'/', '%', '!', '?'};
static const char key_5_sym[] = {'&', '|', '^', '~'};
static const char key_6_sym[] = {';', ':', ',', '.'};
static const char key_7_sym[] = {'"', '\'', '`', '\\'};
static const char key_8_sym[] = {'_', '$', '@', '#'};
static const char key_9_sym[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};

typedef struct {
    uint8_t *fb;
    unsigned w;
    unsigned h;
    unsigned cx;
    unsigned cy;
    uint16_t fg;
    uint16_t bg;
} lcd_con_t;

volatile uint16_t gpio_data[16];
volatile lcd_con_t con;
volatile char input_box[256] = { '\0' };
volatile char output_box[256] = { '\0' };
volatile uint8_t input_read_pos = 0, input_write_pos = 0;
volatile bool input_ready = false;
volatile uint8_t output_read_pos = 0, output_write_pos = 0;
volatile SemaphoreHandle_t lcd_mutex = NULL;
volatile SemaphoreHandle_t keypad_mutex = NULL;
volatile SemaphoreHandle_t input_read_mutex = NULL;
volatile SemaphoreHandle_t input_write_mutex = NULL;
volatile SemaphoreHandle_t output_write_mutex = NULL;

volatile void *framebuf_mem = NULL;
volatile uint16_t *framebuf = NULL;

extern void sys_prep_vectors(uint32_t *ttb);
extern void sys_set_handlers(void);

#define SC6530_CLK_CFG_REG (*(volatile uint32_t *)0x8b000040u)

typedef enum {
    CPU_FREQ_26MHZ  = 0, /* 00: 26 MHz  */
    CPU_FREQ_208MHZ = 1, /* 01: 208 MHz */
    CPU_FREQ_104MHZ = 2, /* 10: 104 MHz */
    CPU_FREQ_156MHZ = 3  /* 11: 156 MHz */
} cpu_freq_t;

static volatile cpu_freq_t g_cpu_freq = CPU_FREQ_208MHZ;

void cpu_set_freq(cpu_freq_t freq) {
    if (g_cpu_freq == freq) {
        return;
    }

    portENTER_CRITICAL();
    uint32_t reg = SC6530_CLK_CFG_REG;
    reg |= (1u << 2);                  /* AHB = CPU/2 koru (PSRAM/LCDC guvenligi) */
    SC6530_CLK_CFG_REG = (reg & ~3u) | ((uint32_t)freq & 3u);
    g_cpu_freq = freq;
    for (volatile int i = 0; i < 64; i++) {} /* kisa yerlesme suresi */
    portEXIT_CRITICAL();
}

extern void cpu_wfi(void);

void vApplicationIdleHook(void) {
    cpu_freq_t prev = g_cpu_freq;
    cpu_set_freq(CPU_FREQ_26MHZ);
    cpu_wfi();
    cpu_set_freq(prev);
}

static void mmu_init(void) {
    const uint32_t fw_addr  = 0x30000000u;
    const uint32_t ram_addr = 0x34000000u;
    const uint32_t ram_size = 4u << 20; /* 4 MB PSRAM */
    volatile uint32_t *tab  = (volatile uint32_t *)(ram_addr + ram_size - 0x4000u);
    const uint32_t ro_domain = 1u << 5;
    const uint32_t cb        = 3u << 2; /* cached + buffered */

    /* IRAM 1..3 ac (vektorler 0x40019000 adresine kopyalanacak) */
    *(volatile uint32_t *)0x8b0001a0u |= 7u << 19;

    unsigned i;
    for (i = 0; i < 0x40; i++)
        tab[i] = (i << 20) | ro_domain | 0x12u;
    for (; i < 0x901; i++)
        tab[i] = (i << 20) | (3u << 10) | 0x12u;
    for (; i < 0x1000; i++)
        tab[i] = 0u;

    tab[CHIPRAM_ADDR >> 20] |= cb;
    for (i = 0; i < (ram_size >> 20); i++)
        tab[(ram_addr >> 20) | i] |= cb;

    for (i = 0; i < 16; i++) {
        uint32_t j = (fw_addr >> 20) + i;
        tab[j] = (j << 20) | ro_domain | cb | 0x12u;
    }

    enable_mmu((uint32_t *)tab, 0x57u);
    sys_prep_vectors((uint32_t *)tab);
}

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

static void lcd_con_newline(void) {
    unsigned line_h = COZETTE_GLYPH_H;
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

static void vTaskRefresh(void *pvParameters) {
    (void)pvParameters;
    for (;;) {
        if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
        sys_start_refresh();
        sys_wait_refresh();
        if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
        vTaskDelay(pdMS_TO_TICKS(32));
    }
}

void clean_input_box(char *input_box, int n) {
    for (int i = 0; i < n; i++) {
        input_box[i] = '\n';
    }
}

void input_submit(char c) {
    input_box[input_write_pos] = c;
    lcd_putc(c);
    input_write_pos++;
}

char key_wraparound(const char *key_chars, int *i, int max) {
    int n = *i;
    if (n < 0 || n >= max)
        n = 0;
    char c = key_chars[n];
    *i = (n + 1) % max;
    return c;
}

static void lcd_backspace(void) {
    if (con.cx >= COZETTE_ADVANCE_X) {
        con.cx -= COZETTE_ADVANCE_X;
    } else if (con.cy >= COZETTE_GLYPH_H) {
        con.cy -= COZETTE_GLYPH_H;
        con.cx = (con.w / COZETTE_ADVANCE_X - 1) * COZETTE_ADVANCE_X;
    } else {
        return;
    }
    fill_rect_rgb565(con.cx, con.cy, COZETTE_ADVANCE_X, COZETTE_GLYPH_H, con.bg);
}

static char last_cmd[256];
static uint8_t last_cmd_len = 0;

static void vTaskKeypad(void *pvParameters) {
    (void)pvParameters;
    int key, prev_key = 0, repeats = 0, wait_ticks = 0;
    uint8_t modmask = 0;
    uint8_t line_start = input_write_pos;
    char c = 0;

    for (;;) {
        int type = sys_event(&key);
        if (type == EVENT_KEYDOWN) {
            if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
            if (input_write_mutex != NULL) xSemaphoreTake(input_write_mutex, portMAX_DELAY);

            wait_ticks = 0;

            /* UP: mevcut satiri temizle ve son komutu geri yaz */
            if (key == KEYPAD_UP) {
                if (c != 0) {
                    fill_rect_rgb565(con.cx, con.cy, COZETTE_ADVANCE_X, COZETTE_GLYPH_H, con.bg);
                    c = 0;
                    repeats = 0;
                }
                while (input_write_pos != line_start) {
                    input_write_pos--;
                    input_box[input_write_pos] = '\0';
                    lcd_backspace();
                }
                for (uint8_t i = 0; i < last_cmd_len; i++) {
                    input_submit(last_cmd[i]);
                }
                prev_key = 0;
                if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                continue;
            } 
            /* LEFT / RIGHT: mevcut satir icinde imlec navigasyonu */
            if (key == KEYPAD_LEFT || key == KEYPAD_RIGHT) {
                if (c != 0) {
                    fill_rect_rgb565(con.cx, con.cy, COZETTE_ADVANCE_X, COZETTE_GLYPH_H, con.bg);
                    c = 0;
                    repeats = 0;
                }
                if (key == KEYPAD_LEFT && input_write_pos > line_start) {
                    input_write_pos--;
                    if (con.cx >= COZETTE_ADVANCE_X) {
                        con.cx -= COZETTE_ADVANCE_X;
                    } else if (con.cy >= COZETTE_GLYPH_H) {
                        con.cy -= COZETTE_GLYPH_H;
                        con.cx = (con.w / COZETTE_ADVANCE_X - 1) * COZETTE_ADVANCE_X;
                    }
                } else if (key == KEYPAD_RIGHT && input_box[input_write_pos] != '\0') {
                    lcd_putc(input_box[input_write_pos]);
                    input_write_pos++;
                }
                prev_key = 0;
                if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                continue;
            }
            /* RSOFT: once bekleyen onizlemeyi iptal et, yoksa son harfi sil */
            if (key == KEYPAD_RSOFT) {
                if (c != 0) {
                    fill_rect_rgb565(con.cx, con.cy, COZETTE_ADVANCE_X, COZETTE_GLYPH_H, con.bg);
                    c = 0;
                    repeats = 0;
                    prev_key = 0;
                } else if (input_write_pos != input_read_pos) {
                    input_write_pos--;
                    input_box[input_write_pos] = '\0';
                    lcd_backspace();
                }
                if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                continue;
            }

            /* * : JS sembol modu, # : buyuk harf modu */
            if (key == KEYPAD_STAR || key == KEYPAD_HASH) {
                if (c != 0) {
                    input_submit(c);
                    c = 0;
                    repeats = 0;
                }
                if (key == KEYPAD_STAR) modmask ^= MOD_SYM;
                if (key == KEYPAD_HASH) modmask ^= MOD_SHIFT;
                prev_key = 0;
                if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                continue;
            }

            /* Farkli bir tusa basildiysa bekleyen karakteri onayla */
            if (c != 0 && key != prev_key) {
                input_submit(c);
                c = 0;
                repeats = 0;
            }

#define PICK_KEY(abc, sym) \
    ((modmask & MOD_SYM) \
        ? key_wraparound(sym, &repeats, sizeof(sym)) \
        : key_wraparound(abc, &repeats, sizeof(abc)))

            switch (key) {
                case KEYPAD_1: c = PICK_KEY(key_1_abc, key_1_sym); break;
                case KEYPAD_2: c = PICK_KEY(key_2_abc, key_2_sym); break;
                case KEYPAD_3: c = PICK_KEY(key_3_abc, key_3_sym); break;
                case KEYPAD_4: c = PICK_KEY(key_4_abc, key_4_sym); break;
                case KEYPAD_5: c = PICK_KEY(key_5_abc, key_5_sym); break;
                case KEYPAD_6: c = PICK_KEY(key_6_abc, key_6_sym); break;
                case KEYPAD_7: c = PICK_KEY(key_7_abc, key_7_sym); break;
                case KEYPAD_8: c = PICK_KEY(key_8_abc, key_8_sym); break;
                case KEYPAD_9: c = PICK_KEY(key_9_abc, key_9_sym); break;
                case KEYPAD_0:
                    input_submit(' ');
                    c = 0;
                    repeats = 0;
                    break;
                case KEYPAD_CENTER: {
                    while (input_box[input_write_pos] != '\0') {
                        input_write_pos++;
                    }
                    uint8_t len = (uint8_t)(input_write_pos - line_start);
                    if (len > 0) {
                        for (uint8_t i = 0; i < len; i++) {
                            last_cmd[i] = input_box[(uint8_t)(line_start + i)];
                        }
                        last_cmd_len = len;
                    }
                    input_submit('\n');
                    line_start = input_write_pos;
                    input_ready = true;
                    c = 0;
                    repeats = 0;
                    break;
                }
                default:
                    break;
            }
#undef PICK_KEY

            if (!(modmask & MOD_SYM) && (modmask & MOD_SHIFT) && c >= 'a' && c <= 'z') {
                c = (char)(c - ('a' - 'A'));
            }

            prev_key = key;
            if (c != 0) {
                lcd_key_preview(c);
            }

            if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
            if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
        } else {
            vTaskDelay(pdMS_TO_TICKS(20));
            if (c != 0) {
                wait_ticks++;
                if (wait_ticks >= 50) { /* ~1 saniye sonra otomatik onayla */
                    if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
                    if (input_write_mutex != NULL) xSemaphoreTake(input_write_mutex, portMAX_DELAY);
                    input_submit(c);
                    c = 0;
                    repeats = 0;
                    wait_ticks = 0;
                    if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                    if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                }
            }
        }
    }
}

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

    mmu_init();
    sys_data.brightness = 50;
    sys_data.charge     = -1;
    sys_data.spi_mode   = 3;
    sys_data.bl_gpio    = 0xff;
    sys_data.page_reset = 0xff;

    uint32_t fw_first = *(volatile uint32_t *)0x30000000u;
    intptr_t fw_addr  = (fw_first == 0u || fw_first == 0xffffffffu) ? 0 : 0x30000000;
    scan_firmware(fw_addr);
    sys_init();
    sys_set_handlers();
    lcd_system_init();
    plot_init((uint8_t *)framebuf, 128, 160);
    lcd_printf("BlueOS v0.0.1\n");

    lcd_mutex = xSemaphoreCreateMutex();
    keypad_mutex = xSemaphoreCreateMutex();
    input_read_mutex = xSemaphoreCreateMutex();
    input_write_mutex = xSemaphoreCreateMutex();
    output_write_mutex = xSemaphoreCreateMutex();

    xTaskCreate(vTaskKeypad,  "key",   512,  NULL, tskIDLE_PRIORITY + 3, NULL);
    xTaskCreate(vTaskRefresh, "vsync", 512,  NULL, tskIDLE_PRIORITY + 2, NULL);
    xTaskCreate(vTaskUsbShell, "usbshell", 2048, NULL, tskIDLE_PRIORITY + 2, NULL);
    xTaskCreate(vTaskRepl,    "repl",  4096, NULL, tskIDLE_PRIORITY, NULL);

    usb_init();
    usb_irq_enable();

    /* Preemptive scheduler baslar, normalde geri donmez */
    vTaskStartScheduler();

    /* Yetersiz heap varsa buraya duser */
    lcd_printf("Scheduler failed!\n");
    for (;;) {}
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
