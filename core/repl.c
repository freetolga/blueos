#include <string.h>
#include <stdbool.h>
#include "kernel.h" /* input_box, input_read_pos, input_write_pos, input_write_mutex */
#include "microrl.h"
#include "jerryscript.h"
#include "lcd.h"
#include "keypad.h"

#define ML_BUF_SIZE 1024

static microrl_t g_rl;
static char g_ml_buf[ML_BUF_SIZE];
static size_t g_ml_len = 0;
static int wrap_rows = 0;
static bool cursor_drawn = false;
static unsigned cursor_x = 0;
static unsigned cursor_y = 0;
static void repl_print(const char *s);
static void repl_cursor_show(void);
static void repl_cursor_hide(void);
void js_fs_register(void);
void js_native_api_register(void);

static int repl_getc(void) {
    for (;;) {
        if (input_write_mutex != NULL) xSemaphoreTake(input_write_mutex, portMAX_DELAY);
        if (input_read_pos != input_write_pos) {
            int ch = (unsigned char)input_box[input_read_pos++];
            if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
            return ch;
        }
        if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);

        if (input_ready_sem != NULL) {
            xSemaphoreTake(input_ready_sem, portMAX_DELAY);
        }
    }
}

/* Basit parantez/suslu parantez denge kontrolu (string icini yoksayar) */
static int js_brace_balance(const char *s) {
    int depth = 0;
    char quote = 0;
    for (; *s; s++) {
        if (quote) {
            if (*s == '\\' && s[1]) { s++; continue; }
            if (*s == quote) quote = 0;
            continue;
        }
        if (*s == '\'' || *s == '"' || *s == '`') {
            quote = *s;
        } else if (*s == '{' || *s == '(' || *s == '[') {
            depth++;
        } else if (*s == '}' || *s == ')' || *s == ']') {
            depth--;
        }
    }
    return depth;
}

static void repl_eval_buffer(void) {
    jerry_value_t res = jerry_eval((const jerry_char_t *)g_ml_buf, g_ml_len, JERRY_PARSE_NO_OPTS);
    if (jerry_value_is_error(res)) {
        jerry_value_t err = jerry_get_value_from_error(res, true);
        jerry_value_t str = jerry_value_to_string(err);
        char buf[128];
        jerry_size_t n = jerry_string_to_utf8_char_buffer(str, (jerry_char_t *)buf, sizeof(buf) - 1);
        buf[n] = '\0';
        repl_print("Err: ");
        repl_print(buf);
        lcd_putc('\n');
        jerry_release_value(str);
        jerry_release_value(err);
    } else if (!jerry_value_is_undefined(res)) {
        jerry_value_t str = jerry_value_to_string(res);
        char buf[128];
        jerry_size_t n = jerry_string_to_utf8_char_buffer(str, (jerry_char_t *)buf, sizeof(buf) - 1);
        buf[n] = '\0';
        repl_print(buf);
        lcd_putc('\n');
        jerry_release_value(str);
    }
    jerry_release_value(res);
    lcd_mark_dirty();
}

/* microrl Enter callback'i */
static int repl_execute(int argc, const char * const *argv) {
    (void)argc; (void)argv;

    /* microrl'in ham satirini al (bosluklar korunur) */
    const char *line = g_rl.cmdline;
    size_t len = strlen(line);

    /* Bos satirsa ve coklu satir modundaysa iptal et */
    if (len == 0 && g_ml_len > 0) {
        g_ml_len = 0;
        g_ml_buf[0] = '\0';
        g_rl.prompt_str = ">";
        return 0;
    }

    if (g_ml_len + len + 2 < ML_BUF_SIZE) {
        memcpy(g_ml_buf + g_ml_len, line, len);
        g_ml_len += len;
        g_ml_buf[g_ml_len++] = '\n';
        g_ml_buf[g_ml_len] = '\0';
    }

    if (js_brace_balance(g_ml_buf) > 0) {
        /* Blok henuz kapanmadi -> sonraki satiri iste */
        g_rl.prompt_str = "...";
        return 0;
    }

    /* Blok kapandi -> calistir ve sifirla */
    repl_eval_buffer();
    g_ml_len = 0;
    g_ml_buf[0] = '\0';
    g_rl.prompt_str = ">";
    return 0;
}

static void repl_print(const char *s) {
    if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
    repl_cursor_hide();

    while (*s) {
        if (s[0] == '\033' && s[1] == '[') {
            s += 2;
            int n = 0;
            while (*s >= '0' && *s <= '9') { n = n * 10 + (*s++ - '0'); }
            if (n == 0) n = 1;
            char cmd = *s ? *s++ : 0;

            if (cmd == 'D') { /* Sola git */
                unsigned cols = con.w / FONT_ADVANCE_X;
                while (n-- > 0) {
                    if (con.cx >= FONT_ADVANCE_X) {
                        con.cx -= FONT_ADVANCE_X;
                    } else if (wrap_rows > 0 && con.cy >= FONT_GLYPH_H) {
                        con.cy -= FONT_GLYPH_H;
                        con.cx = (cols - 1u) * FONT_ADVANCE_X;
                        wrap_rows--;
                    }
                }
            } else if (cmd == 'C') { /* Saga git */
                while (n-- > 0) {
                    con.cx += FONT_ADVANCE_X;
                    if (con.cx + FONT_ADVANCE_X > con.w) {
                        lcd_con_newline();
                        wrap_rows++;
                    }
                }
            } else if (cmd == 'K') { /* Satir sonuna kadar sil */
                fill_rect_rgb565(con.cx, con.cy, con.w - con.cx, FONT_GLYPH_H, con.bg);
            }
            continue;
        }
        if (*s == '\r') {
            if (wrap_rows > 0 && con.cy >= (unsigned)wrap_rows * FONT_GLYPH_H) {
                con.cy -= (unsigned)wrap_rows * FONT_GLYPH_H;
            }
            wrap_rows = 0;
            con.cx = 0;
        } else if (*s == '\b') {
            lcd_backspace();
        } else {
            if (*s == '\n') {
                wrap_rows = 0;
            } else if (*s >= ' ' && con.cx + FONT_ADVANCE_X > con.w) {
                wrap_rows++;
            }
            lcd_putc(*s);
        }
        s++;
    }

    repl_cursor_show();
    lcd_mark_dirty();
    if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
}

void vTaskRepl(void *pvParameters) {
    (void)pvParameters;
    jerry_init(JERRY_INIT_EMPTY);
    microrl_init(&g_rl, repl_print);
    js_fs_register();
    js_native_api_register();
    microrl_set_execute_callback(&g_rl, repl_execute);
    int c = 0;
    while((c = repl_getc()) >= 0) {
        microrl_insert_char(&g_rl, c);
        lcd_mark_dirty();
    }
}

static void repl_cursor_hide(void) {
    if (cursor_drawn) {
        invert_rect_rgb565(cursor_x, cursor_y, FONT_ADVANCE_X, FONT_GLYPH_H);
        cursor_drawn = false;
    }
}

static void repl_cursor_show(void) {
    if (!cursor_drawn && con.cx + FONT_ADVANCE_X <= con.w && con.cy + FONT_GLYPH_H <= con.h) {
        cursor_x = con.cx;
        cursor_y = con.cy;
        invert_rect_rgb565(cursor_x, cursor_y, FONT_ADVANCE_X, FONT_GLYPH_H);
        cursor_drawn = true;
    }
}
