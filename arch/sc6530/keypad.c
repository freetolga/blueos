#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "keypad.h"
#include "lcd.h"
#include "kernel.h"

#define SCREEN_TIMEOUT_MS   30000u
#define KEY_COMMIT_MS       1000u
#define MOD_SHIFT           (1u << 0) /* # tusu: buyuk harf */
#define MOD_SYM             (1u << 1) /* * tusu: JS sembolleri */

typedef struct {
    int type;
    int key;
} keypad_evt_t;

typedef struct {
    char c;
    int key;
    int prev_key;
    int repeats;
    uint8_t modmask;
    uint8_t line_start;
} keypad_state_t;

typedef void (*keypad_fn_t)(keypad_state_t *s);

static char last_cmd[256];
static uint8_t last_cmd_len = 0;

volatile SemaphoreHandle_t keypad_mutex = NULL;
volatile SemaphoreHandle_t input_ready_sem = NULL;
static QueueHandle_t g_keypad_queue = NULL;
static bool g_screen_on = true;
static bool g_swallow_keyup = false;

static const char * const key_abc[9] = {
    ",.?!'\"-@;/_1",
    "abc2",
    "def3",
    "ghi4",
    "jkl5",
    "mno6",
    "pqrs7",
    "tuv8",
    "wxyz9",
};

static const char * const key_sym[9] = {
    "(){}",
    "[]<>",
    "=+-*",
    "/%!?",
    "&|^~",
    ";:,.",
    "\"'`\\",
    "_$@#",
    "0123456789",
};

static const char * const * const key_lut[2] = {
    key_abc,
    key_sym,
};

void keypad_irq_init(void) {
    if (!g_keypad_queue) {
        g_keypad_queue = xQueueCreate(16, sizeof(keypad_evt_t));
    }
    if (!input_ready_sem) {
        input_ready_sem = xSemaphoreCreateBinary();
    }
}

/* SC6530 KPD IRQ handler icinden cagrilir */
void keypad_irq_push_from_isr(int type, int key, BaseType_t *pxHigherPriorityTaskWoken) {
    if (!g_keypad_queue) return;
    keypad_evt_t evt = { .type = type, .key = key };
    xQueueSendFromISR(g_keypad_queue, &evt, pxHigherPriorityTaskWoken);
}

void input_submit(char c) {
    input_box[input_write_pos] = c;
    lcd_putc(c);
    input_write_pos++;
    lcd_mark_dirty();
}

static void finalize_key(keypad_state_t *s) {
    input_submit(s->c);
    s->c = 0;
    s->repeats = 0;
    s->prev_key = 0;
}

static inline char pick_key(const keypad_state_t *s) {
    uint8_t mode = (s->modmask & MOD_SYM) ? 1u : 0u;
    const char *chars = key_lut[mode][s->key - KEYPAD_1];
    size_t len = strlen(chars);
    return chars[s->repeats % (int)len];
}

/* --- Ozel tus fonksiyonlari (mutex vTaskKeypad tarafindan yonetilir) --- */

static void keypad_0_func(keypad_state_t *s) {
    input_submit(' ');
    s->c = 0;
    s->repeats = 0;
}

static void keypad_up_func(keypad_state_t *s) {
    if (s->c != 0) {
        fill_rect_rgb565(con.cx, con.cy, FONT_ADVANCE_X, FONT_GLYPH_H, con.bg);
        s->c = 0;
        s->repeats = 0;
    }
    while (input_write_pos != s->line_start) {
        input_write_pos--;
        input_box[input_write_pos] = '\0';
        lcd_backspace();
    }
    for (uint8_t i = 0; i < last_cmd_len; i++) {
        input_submit(last_cmd[i]);
    }
    s->prev_key = 0;
    lcd_mark_dirty();
}

static void keypad_rsoft_func(keypad_state_t *s) {
    if (s->c != 0) {
        fill_rect_rgb565(con.cx, con.cy, FONT_ADVANCE_X, FONT_GLYPH_H, con.bg);
        s->c = 0;
        s->repeats = 0;
        s->prev_key = 0;
    } else if (input_write_pos != input_read_pos) {
        input_write_pos--;
        input_box[input_write_pos] = '\0';
        lcd_backspace();
    }
    lcd_mark_dirty();
}

static void keypad_center_func(keypad_state_t *s) {
    while (input_box[input_write_pos] != '\0') {
        input_write_pos++;
    }
    uint8_t len = (uint8_t)(input_write_pos - s->line_start);
    if (len > 0) {
        for (uint8_t i = 0; i < len; i++) {
            last_cmd[i] = input_box[(uint8_t)(s->line_start + i)];
        }
        last_cmd_len = len;
    }
    input_submit('\n');
    s->line_start = input_write_pos;
    input_ready = true;
    if (input_ready_sem != NULL) {
        xSemaphoreGive(input_ready_sem);
    }
    s->c = 0;
    s->repeats = 0;
    s->prev_key = 0;
}

static void keypad_nav_func(keypad_state_t *s) {
    if (s->c != 0) {
        fill_rect_rgb565(con.cx, con.cy, FONT_ADVANCE_X, FONT_GLYPH_H, con.bg);
        s->c = 0;
        s->repeats = 0;
    }
    if (s->key == KEYPAD_LEFT && input_write_pos > s->line_start) {
        input_write_pos--;
        if (con.cx >= FONT_ADVANCE_X) {
            con.cx -= FONT_ADVANCE_X;
        } else if (con.cy >= FONT_GLYPH_H) {
            con.cy -= FONT_GLYPH_H;
            con.cx = (con.w / FONT_ADVANCE_X - 1) * FONT_ADVANCE_X;
        }
    } else if (s->key == KEYPAD_RIGHT && input_box[input_write_pos] != '\0') {
        lcd_putc(input_box[input_write_pos]);
        input_write_pos++;
    }
    s->prev_key = 0;
    lcd_mark_dirty();
}

static void keypad_mod_func(keypad_state_t *s) {
    if (s->c != 0) {
        finalize_key(s);
    }
    if (s->key == KEYPAD_STAR) s->modmask ^= MOD_SYM;
    if (s->key == KEYPAD_HASH) s->modmask ^= MOD_SHIFT;
    s->prev_key = 0;
}

/* Belli indiste belli fonksiyon tablosu */
static const keypad_fn_t key_special_funcs[128] = {
    [KEYPAD_0]      = keypad_0_func,
    [KEYPAD_CENTER] = keypad_center_func,
    [KEYPAD_UP]     = keypad_up_func,
    [KEYPAD_RSOFT]  = keypad_rsoft_func,
    [KEYPAD_LEFT]   = keypad_nav_func,
    [KEYPAD_RIGHT]  = keypad_nav_func,
    [KEYPAD_STAR]   = keypad_mod_func,
    [KEYPAD_HASH]   = keypad_mod_func,
};

void vTaskKeypad(void *pvParameters) {
    (void)pvParameters;
    keypad_state_t s = { 0 };
    keypad_evt_t evt;

    keypad_irq_init();

    for (;;) {
        TickType_t wait_ticks;
        if (!g_screen_on) {
            wait_ticks = portMAX_DELAY;
        } else if (s.c != 0) {
            wait_ticks = pdMS_TO_TICKS(KEY_COMMIT_MS);
        } else {
            wait_ticks = pdMS_TO_TICKS(SCREEN_TIMEOUT_MS);
        }

        /* 1. TUS BASILDI */
        if (xQueueReceive(g_keypad_queue, &evt, wait_ticks) == pdTRUE) {
            /* Ekran kapaliyken gelen ilk tus sadece ekrani uyandirsin */
            if (!g_screen_on) {
                if (evt.type == EVENT_KEYDOWN) {
                    sys_brightness(sys_data.brightness);
                    g_screen_on = true;
                    g_swallow_keyup = true;
                }
                continue;
            }
            if (g_swallow_keyup && evt.type == EVENT_KEYUP) {
                g_swallow_keyup = false;
                continue;
            }
            if (evt.type != EVENT_KEYDOWN) {
                continue;
            }

            /* JS uygulamasi aktifse tusu dogrudan oraya yonlendir */
            if (js_native_is_app_active()) {
                js_native_push_key(evt.key);
                continue;
            }

            if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
            if (input_write_mutex != NULL) xSemaphoreTake(input_write_mutex, portMAX_DELAY);

            s.key = evt.key;

            /* Farkli bir tusa basildiysa bekleyen karakteri onayla */
            if (s.c != 0 && s.key != s.prev_key &&
                s.key != KEYPAD_RSOFT && s.key != KEYPAD_UP &&
                s.key != KEYPAD_LEFT && s.key != KEYPAD_RIGHT) {
                finalize_key(&s);
            }

            /* Genel (1-9 LUT) vs Ozel fonksiyon dagitimi */
            if (s.key >= KEYPAD_1 && s.key <= KEYPAD_9) {
                s.c = pick_key(&s);
                s.repeats++;
                if (!(s.modmask & MOD_SYM) && (s.modmask & MOD_SHIFT) &&
                    s.c >= 'a' && s.c <= 'z') {
                    s.c = (char)(s.c - ('a' - 'A'));
                }
                s.prev_key = s.key;
                lcd_key_preview(s.c);
            } else if (s.key >= 0 && s.key < 128 && key_special_funcs[s.key] != NULL) {
                key_special_funcs[s.key](&s);
            }

        unlock:
            if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
            if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
            continue;
        }

        /* 2. TUS BASILMADI (TIMEOUT) */
        if (s.c != 0) {
            /* 1 saniye tus yoksa halihazirdaki tusu sabitle */
            if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
            if (input_write_mutex != NULL) xSemaphoreTake(input_write_mutex, portMAX_DELAY);
            finalize_key(&s);
            goto unlock;
        } else if (g_screen_on) {
            /* 30 saniye tus yoksa ekrani kapat */
            sys_brightness(0);
            g_screen_on = false;
        }
    }
}
