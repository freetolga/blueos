#include "js_native_api.h"
#include "jerryscript.h"

#include <stdint.h>
#include <stddef.h>

/* ---------- Donanim / Simulator HAL ---------- */
#ifndef BLUEOS_SIM
#include "js_baremetal.h"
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
    if (idx >= cnt || !jerry_value_is_number(args[idx])) return def;
    return (int)jerry_get_number_value(args[idx]);
}

/* cls(color=0) */
static jerry_value_t js_cls(const jerry_value_t func_obj, const jerry_value_t this_val,
                            const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val;
    hal_cls((uint16_t)arg_int(args, cnt, 0, 0));
    return jerry_create_undefined();
}

/* rect(x, y, w, h, color) */
static jerry_value_t js_rect(const jerry_value_t func_obj, const jerry_value_t this_val,
                             const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val;
    if (cnt < 5) return jerry_create_undefined();
    hal_rect(arg_int(args, cnt, 0, 0),
             arg_int(args, cnt, 1, 0),
             arg_int(args, cnt, 2, 0),
             arg_int(args, cnt, 3, 0),
             (uint16_t)arg_int(args, cnt, 4, 0xFFFF));
    return jerry_create_undefined();
}

/* pixel(x, y, color) */
static jerry_value_t js_pixel(const jerry_value_t func_obj, const jerry_value_t this_val,
                              const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val;
    if (cnt < 3) return jerry_create_undefined();
    hal_rect(arg_int(args, cnt, 0, 0), arg_int(args, cnt, 1, 0), 1, 1,
             (uint16_t)arg_int(args, cnt, 2, 0xFFFF));
    return jerry_create_undefined();
}

/* rgb(r, g, b) -> RGB565 */
static jerry_value_t js_rgb(const jerry_value_t func_obj, const jerry_value_t this_val,
                            const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val;
    int r = arg_int(args, cnt, 0, 0) & 0xFF;
    int g = arg_int(args, cnt, 1, 0) & 0xFF;
    int b = arg_int(args, cnt, 2, 0) & 0xFF;
    uint16_t c = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    return jerry_create_number(c);
}

/* flip() */
static jerry_value_t js_flip(const jerry_value_t func_obj, const jerry_value_t this_val,
                             const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val; (void)args; (void)cnt;
    hal_flip();
    return jerry_create_undefined();
}

/* key() -> BLUE_KEY_* */
static jerry_value_t js_key(const jerry_value_t func_obj, const jerry_value_t this_val,
                            const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val; (void)args; (void)cnt;
    return jerry_create_number(hal_key());
}

/* sleep(ms) */
static jerry_value_t js_sleep(const jerry_value_t func_obj, const jerry_value_t this_val,
                              const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val;
    int ms = arg_int(args, cnt, 0, 16);
    if (ms > 0) hal_sleep((uint32_t)ms);
    return jerry_create_undefined();
}

/* ticks() -> ms */
static jerry_value_t js_ticks(const jerry_value_t func_obj, const jerry_value_t this_val,
                              const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val; (void)args; (void)cnt;
    return jerry_create_number((double)hal_ticks());
}

/* rand(max) -> 0..max-1 */
static jerry_value_t js_rand(const jerry_value_t func_obj, const jerry_value_t this_val,
                             const jerry_value_t args[], const jerry_length_t cnt) {
    (void)func_obj; (void)this_val;
    int max = arg_int(args, cnt, 0, 2);
    if (max <= 1) return jerry_create_number(0);
    return jerry_create_number((double)(fast_rand() % (uint32_t)max));
}

static void reg_fn(jerry_value_t global, const char *name, jerry_external_handler_t fn) {
    jerry_value_t k = jerry_create_string((const jerry_char_t *)name);
    jerry_value_t v = jerry_create_external_function(fn);
    jerry_value_t r = jerry_set_property(global, k, v);
    jerry_release_value(r);
    jerry_release_value(v);
    jerry_release_value(k);
}

static void reg_num(jerry_value_t global, const char *name, double num) {
    jerry_value_t k = jerry_create_string((const jerry_char_t *)name);
    jerry_value_t v = jerry_create_number(num);
    jerry_value_t r = jerry_set_property(global, k, v);
    jerry_release_value(r);
    jerry_release_value(v);
    jerry_release_value(k);
}

void js_native_api_register(void) {
    jerry_value_t g = jerry_get_global_object();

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

    jerry_release_value(g);
}
