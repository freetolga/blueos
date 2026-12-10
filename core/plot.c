#include "plot.h"
#include "jerryscript.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "jerryscript.h"
#include "js_native_api.h"

#include <stdlib.h>

extern volatile SemaphoreHandle_t lcd_mutex;
extern void lcd_mark_dirty(void);

static uint8_t *g_fb = NULL;
static unsigned g_w = 0;
static unsigned g_h = 0;

static inline void plot_lock(void) {
    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreTake(lcd_mutex, portMAX_DELAY);
}

static inline void plot_unlock(void) {
    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreGive(lcd_mutex);
    lcd_mark_dirty();
}

static inline void put_px(int x, int y, uint16_t color) {
    if (!g_fb || x < 0 || y < 0 || (unsigned)x >= g_w || (unsigned)y >= g_h)
        return;
    size_t off = ((size_t)y * g_w + (size_t)x) * 2;
    g_fb[off]     = (uint8_t)(color & 0xFF);
    g_fb[off + 1] = (uint8_t)(color >> 8);
}

void plot_init(uint8_t *fb, unsigned w, unsigned h) {
    g_fb = fb;
    g_w  = w;
    g_h  = h;
}

void plot_clear(uint16_t bg_color) {
    if (!g_fb) return;
    uint8_t lo = (uint8_t)(bg_color & 0xFF);
    uint8_t hi = (uint8_t)(bg_color >> 8);
    size_t n = (size_t)g_w * g_h * 2;
    for (size_t i = 0; i < n; i += 2) {
        g_fb[i]     = lo;
        g_fb[i + 1] = hi;
    }
}

void plot_line(int x0, int y0, int x1, int y1, uint16_t color) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    for (;;) {
        put_px(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void plot_axes(double xmin, double xmax, double ymin, double ymax, uint16_t color) {
    if (xmax <= xmin || ymax <= ymin) return;

    /* X ekseni (y = 0) */
    if (ymin <= 0.0 && ymax >= 0.0) {
        int y0 = (int)((ymax - 0.0) / (ymax - ymin) * (double)(g_h - 1));
        plot_line(0, y0, (int)g_w - 1, y0, color);
    }

    /* Y ekseni (x = 0) */
    if (xmin <= 0.0 && xmax >= 0.0) {
        int x0 = (int)((0.0 - xmin) / (xmax - xmin) * (double)(g_w - 1));
        plot_line(x0, 0, x0, (int)g_h - 1, color);
    }
}

/* JS: cls([color_rgb565]) */
static jerry_value_t js_cls_handler(const jerry_value_t func_obj,
                                    const jerry_value_t this_val,
                                    const jerry_value_t args_p[],
                                    const jerry_length_t args_cnt) {
    (void)func_obj;
    (void)this_val;
    uint16_t bg = 0x0000;
    if (args_cnt >= 1 && jerry_value_is_number(args_p[0])) {
        bg = (uint16_t)jerry_get_number_value(args_p[0]);
    }
    plot_lock();
    plot_clear(bg);
    plot_unlock();
    return jerry_create_undefined();
}

/* JS: plot(fn, [xmin, xmax, ymin, ymax, color_rgb565]) */
static jerry_value_t js_plot_handler(const jerry_value_t func_obj,
                                     const jerry_value_t this_val,
                                     const jerry_value_t args_p[],
                                     const jerry_length_t args_cnt) {
    (void)func_obj;
    (void)this_val;
    if (args_cnt < 1 || !jerry_value_is_function(args_p[0])) {
        return jerry_create_error(JERRY_ERROR_TYPE,
                                  (const jerry_char_t *)"plot(fn, [xmin, xmax, ymin, ymax, color])");
    }

    jerry_value_t fn = args_p[0];
    double xmin = (args_cnt >= 2 && jerry_value_is_number(args_p[1])) ? jerry_get_number_value(args_p[1]) : -10.0;
    double xmax = (args_cnt >= 3 && jerry_value_is_number(args_p[2])) ? jerry_get_number_value(args_p[2]) :  10.0;
    double ymin = (args_cnt >= 4 && jerry_value_is_number(args_p[3])) ? jerry_get_number_value(args_p[3]) : -10.0;
    double ymax = (args_cnt >= 5 && jerry_value_is_number(args_p[4])) ? jerry_get_number_value(args_p[4]) :  10.0;
    uint16_t color = (args_cnt >= 6 && jerry_value_is_number(args_p[5]))
                     ? (uint16_t)jerry_get_number_value(args_p[5])
                     : 0x07E0; /* varsayilan yesil */

    if (!g_fb || g_w < 2 || g_h < 2 || xmax <= xmin || ymax <= ymin) {
        return jerry_create_undefined();
    }

    plot_lock();
    plot_clear(0x0000);
    plot_axes(xmin, xmax, ymin, ymax, 0x4208); /* koyu gri eksen */

    int has_prev = 0;
    int prev_x = 0, prev_y = 0;
    double dx = (xmax - xmin) / (double)(g_w - 1);
    double inv_yrange = (double)(g_h - 1) / (ymax - ymin);
    jerry_value_t undef = jerry_create_undefined();

    for (unsigned px = 0; px < g_w; px++) {
        double x = xmin + (double)px * dx;
        jerry_value_t jx = jerry_create_number(x);
        jerry_value_t jy = jerry_call_function(fn, undef, &jx, 1);
        jerry_release_value(jx);

        if (jerry_value_is_error(jy) || !jerry_value_is_number(jy)) {
            jerry_release_value(jy);
            has_prev = 0;
            continue;
        }

        double y = jerry_get_number_value(jy);
        jerry_release_value(jy);

        if (!__builtin_isfinite(y)) {
            has_prev = 0;
            continue;
        }

        int py = (int)((ymax - y) * inv_yrange);
        if (py < -256 || py > (int)g_h + 256) {
            /* Asimptot sicramasini cizme (orn: tan(x), 1/x) */
            has_prev = 0;
            continue;
        }

        if (has_prev) {
            plot_line(prev_x, prev_y, (int)px, py, color);
        } else {
            put_px((int)px, py, color);
        }
        prev_x = (int)px;
        prev_y = py;
        has_prev = 1;
    }

    jerry_release_value(undef);
    plot_unlock();
    return jerry_create_undefined();
}

static void register_fn(jerry_value_t global, const char *name, jerry_external_handler_t fn) {
    jerry_value_t prop = jerry_create_string((const jerry_char_t *)name);
    jerry_value_t func = jerry_create_external_function(fn);
    jerry_value_t res  = jerry_set_property(global, prop, func);
    jerry_release_value(res);
    jerry_release_value(func);
    jerry_release_value(prop);
}

void plot_register_js(void) {
    jerry_value_t global = jerry_get_global_object();
    register_fn(global, "plot", js_plot_handler);
    register_fn(global, "cls",  js_cls_handler);
    jerry_release_value(global);
}
