#include "js_native_api.h"
#include "jerryscript.h"

#include <stdint.h>
#include <stddef.h>

/* ---------- Donanim / Simulator HAL ---------- */
#ifndef BLUEOS_SIM
#include "syscode.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"


typedef struct {
    uint8_t *fb;
    unsigned w;
    unsigned h;
    unsigned cx;
    unsigned cy;
    uint16_t fg;
    uint16_t bg;
} lcd_con_t;

extern volatile lcd_con_t con;
extern volatile SemaphoreHandle_t lcd_mutex;

#define X(num, name) KEYPAD_##name = num,
enum { KEYPAD_ENUM(X) };
#undef X

static inline void hal_lock(void) {
    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreTake(lcd_mutex, portMAX_DELAY);
}

static inline void hal_unlock(void) {
    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreGive(lcd_mutex);
}

static int hal_scr_w(void) { return (int)con.w; }
static int hal_scr_h(void) { return (int)con.h; }

static void hal_rect(int x, int y, int w, int h, uint16_t color) {
    if (!con.fb || w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > (int)con.w ? (int)con.w : x + w;
    int y1 = y + h > (int)con.h ? (int)con.h : y + h;
    uint8_t lo = (uint8_t)(color & 0xFFu);
    uint8_t hi = (uint8_t)(color >> 8);

    hal_lock();
    for (int py = y0; py < y1; py++) {
        size_t off = ((size_t)py * con.w + (size_t)x0) * 2u;
        for (int px = x0; px < x1; px++) {
            con.fb[off++] = lo;
            con.fb[off++] = hi;
        }
    }
    hal_unlock();
}

static void hal_cls(uint16_t color) {
    hal_rect(0, 0, (int)con.w, (int)con.h, color);
}

static void hal_flip(void) {
    /* B310E dogrudan framebuffer'a cizer; gerekirse LCD flush buraya eklenir */
}

#include "queue.h"

static QueueHandle_t g_key_queue = NULL;
static volatile bool g_app_active = false;

static int map_hw_key(int k) {
    switch (k) {
        case KEYPAD_UP:
        case KEYPAD_2:     return BLUE_KEY_UP;
        case KEYPAD_DOWN:
        case KEYPAD_8:     return BLUE_KEY_DOWN;
        case KEYPAD_LEFT:
        case KEYPAD_4:     return BLUE_KEY_LEFT;
        case KEYPAD_RIGHT:
        case KEYPAD_6:     return BLUE_KEY_RIGHT;
        case KEYPAD_CENTER:
        case KEYPAD_5:     return BLUE_KEY_OK;
        case KEYPAD_RSOFT:
        case KEYPAD_LSOFT: return BLUE_KEY_BACK;
        default:           return BLUE_KEY_NONE;
    }
}

void js_native_set_app_active(bool active) {
    if (g_key_queue == NULL) {
        g_key_queue = xQueueCreate(16, sizeof(int));
    }
    if (active && g_key_queue != NULL) {
        xQueueReset(g_key_queue);
    }
    g_app_active = active;
}

bool js_native_is_app_active(void) {
    return g_app_active;
}

void js_native_push_key(int hw_key) {
    if (!g_app_active || g_key_queue == NULL) return;
    int mapped = map_hw_key(hw_key);
    if (mapped != BLUE_KEY_NONE) {
        xQueueSend(g_key_queue, &mapped, 0);
    }
}

static int hal_key(void) {
    if (g_key_queue == NULL) return BLUE_KEY_NONE;
    int k = BLUE_KEY_NONE;
    if (xQueueReceive(g_key_queue, &k, 0) == pdTRUE) {
        return k;
    }
    return BLUE_KEY_NONE;
}

static void hal_sleep(uint32_t ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static uint32_t hal_ticks(void) {
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

#else
/* SDL3 simulatoru bu 7 fonksiyonu saglar */
extern int      hal_scr_w(void);
extern int      hal_scr_h(void);
extern void     hal_cls(uint16_t color);
extern void     hal_rect(int x, int y, int w, int h, uint16_t color);
extern void     hal_flip(void);
extern int      hal_key(void);
extern void     hal_sleep(uint32_t ms);
extern uint32_t hal_ticks(void);
#endif

/* ---------- Hizli Tamsayi PRNG (xorshift32) ---------- */
static uint32_t g_rng_state = 0x12345678u;

static uint32_t fast_rand(void) {
    uint32_t x = g_rng_state ^ hal_ticks();
    if (x == 0) x = 0xA3C59AC3u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}

/* ---------- JerryScript Yardimcilari ---------- */
static int arg_int(const jerry_value_t args[], jerry_length_t cnt, jerry_length_t idx, int def) {
    if (idx >= cnt) return def;
    return (int)jerry_value_as_int32(args[idx]);
}

/* cls(color=0) */
static jerry_value_t js_cls(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci;
    hal_cls((uint16_t)arg_int(args, cnt, 0, 0));
    return jerry_undefined();
}

/* rect(x, y, w, h, color) */
static jerry_value_t js_rect(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci;
    if (cnt < 5) return jerry_undefined();
    hal_rect(arg_int(args, cnt, 0, 0),
             arg_int(args, cnt, 1, 0),
             arg_int(args, cnt, 2, 0),
             arg_int(args, cnt, 3, 0),
             (uint16_t)arg_int(args, cnt, 4, 0xFFFF));
    return jerry_undefined();
}

/* pixel(x, y, color) */
static jerry_value_t js_pixel(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci;
    if (cnt < 3) return jerry_undefined();
    hal_rect(arg_int(args, cnt, 0, 0), arg_int(args, cnt, 1, 0), 1, 1,
             (uint16_t)arg_int(args, cnt, 2, 0xFFFF));
    return jerry_undefined();
}

/* rgb(r, g, b) -> RGB565 */
static jerry_value_t js_rgb(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci;
    int r = arg_int(args, cnt, 0, 0) & 0xFF;
    int g = arg_int(args, cnt, 1, 0) & 0xFF;
    int b = arg_int(args, cnt, 2, 0) & 0xFF;
    uint16_t c = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    return jerry_number(c);
}

/* flip() */
static jerry_value_t js_flip(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci; (void)args; (void)cnt;
    hal_flip();
    return jerry_undefined();
}

/* key() -> BLUE_KEY_* */
static jerry_value_t js_key(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci; (void)args; (void)cnt;
    return jerry_number(hal_key());
}

/* sleep(ms) */
static jerry_value_t js_sleep(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci;
    int ms = arg_int(args, cnt, 0, 16);
    if (ms > 0) hal_sleep((uint32_t)ms);
    return jerry_undefined();
}

/* ticks() -> ms */
static jerry_value_t js_ticks(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci; (void)args; (void)cnt;
    return jerry_number((double)hal_ticks());
}

/* rand(max) -> 0..max-1 */
static jerry_value_t js_rand(const jerry_call_info_t *ci, const jerry_value_t args[], jerry_length_t cnt) {
    (void)ci;
    int max = arg_int(args, cnt, 0, 2);
    if (max <= 1) return jerry_number(0);
    return jerry_number((double)(fast_rand() % (uint32_t)max));
}

static void reg_fn(jerry_value_t global, const char *name, jerry_external_handler_t fn) {
    jerry_value_t k = jerry_string_sz(name);
    jerry_value_t v = jerry_function_external(fn);
    jerry_value_t r = jerry_object_set(global, k, v);
    jerry_value_free(r);
    jerry_value_free(v);
    jerry_value_free(k);
}

static void reg_num(jerry_value_t global, const char *name, double num) {
    jerry_value_t k = jerry_string_sz(name);
    jerry_value_t v = jerry_number(num);
    jerry_value_t r = jerry_object_set(global, k, v);
    jerry_value_free(r);
    jerry_value_free(v);
    jerry_value_free(k);
}

void js_native_api_register(void) {
    jerry_value_t g = jerry_current_realm();

    reg_fn(g, "cls",   js_cls);
    reg_fn(g, "rect",  js_rect);
    reg_fn(g, "pixel", js_pixel);
    reg_fn(g, "rgb",   js_rgb);
    reg_fn(g, "flip",  js_flip);
    reg_fn(g, "key",   js_key);
    reg_fn(g, "sleep", js_sleep);
    reg_fn(g, "ticks", js_ticks);
    reg_fn(g, "rand",  js_rand);

    reg_num(g, "SCR_W",     hal_scr_w());
    reg_num(g, "SCR_H",     hal_scr_h());
    reg_num(g, "KEY_NONE",  BLUE_KEY_NONE);
    reg_num(g, "KEY_UP",    BLUE_KEY_UP);
    reg_num(g, "KEY_DOWN",  BLUE_KEY_DOWN);
    reg_num(g, "KEY_LEFT",  BLUE_KEY_LEFT);
    reg_num(g, "KEY_RIGHT", BLUE_KEY_RIGHT);
    reg_num(g, "KEY_OK",    BLUE_KEY_OK);
    reg_num(g, "KEY_BACK",  BLUE_KEY_BACK);

    jerry_value_free(g);
}
