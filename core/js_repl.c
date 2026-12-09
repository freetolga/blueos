#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "jerryscript.h"
#include "plot.h"

/* --- Kendi donanim I/O fonksiyonlarini buraya bagla --- */
extern int  repl_getc(void);          /* 1 bayt oku (bloklayici) */
extern void repl_puts(const char *s); /* string yaz (USB / lcd_printf) */

static void repl_putc(char c) {
    char b[2] = { c, '\0' };
    repl_puts(b);
}

extern void js_fs_register(void);
extern void js_native_api_register(void);

/* jerry_value_t -> UTF-8 string yazdirma yardimcisi */
static void print_jerry_val(jerry_value_t val) {
    jerry_value_t str = jerry_value_to_string(val);
    if (!jerry_value_is_exception(str)) {
        jerry_char_t buf[128];
        jerry_size_t sz = jerry_string_to_buffer(str, JERRY_ENCODING_UTF8,
                                                 buf, sizeof(buf) - 1);
        buf[sz] = '\0';
        repl_puts((const char *)buf);
    }
    jerry_value_free(str);
}

/* JS icinden print(...) cagrisi */
static jerry_value_t js_print_handler(const jerry_call_info_t *call_info_p,
                                      const jerry_value_t args_p[],
                                      const jerry_length_t args_cnt) {
    (void)call_info_p;
    for (jerry_length_t i = 0; i < args_cnt; i++) {
        if (i > 0) repl_putc(' ');
        print_jerry_val(args_p[i]);
    }
    repl_puts("\r\n");
    return jerry_undefined();
}

static void register_print(void) {
    jerry_value_t global = jerry_current_realm();
    jerry_value_t name   = jerry_string_sz("print");
    jerry_value_t func   = jerry_function_external(js_print_handler);

    jerry_value_t res = jerry_object_set(global, name, func);
    jerry_value_free(res);
    jerry_value_free(func);
    jerry_value_free(name);
    jerry_value_free(global);
}

/* Satir okuyucu (backspace + echo destekli) */
static size_t read_line(char *buf, size_t max_len) {
    size_t len = 0;
    for (;;) {
        int c = repl_getc();
        if (c < 0) continue;

        if (c == '\r' || c == '\n') {
            repl_puts("\r\n");
            buf[len] = '\0';
            return len;
        }
        if (c == '\b' || c == 0x7f) {
            if (len > 0) {
                len--;
                repl_puts("\b \b");
            }
            continue;
        }
        if (len + 1 < max_len && c >= 0x20 && c < 0x7f) {
            buf[len++] = (char)c;
            repl_putc((char)c);
        }
    }
}

void js_repl_run(void) {
    char line[256];
    repl_puts("[R1]\n");
    jerry_init(JERRY_INIT_EMPTY);
    repl_puts("[R1]\n");
    plot_register_js();
    js_fs_register();
    js_native_api_register();
    repl_puts("[R1]\n");

    for (;;) {
        repl_puts("js> ");
        size_t len = 0;
        for (;;) {
            int ch = repl_getc();
            if (ch == '\n' || ch == '\r') break;
            if (len + 1 < sizeof(line)) {
                line[len++] = (char)ch;
            }
        }
        line[len] = '\0';
        if (len == 0) continue;

        jerry_value_t res = jerry_eval((const jerry_char_t *)line, len, JERRY_PARSE_NO_OPTS);
        if (jerry_value_is_exception(res)) {
            res = jerry_exception_value(res, true);
            repl_puts("Err: ");
        }

        jerry_value_t str = jerry_value_to_string(res);
        if (!jerry_value_is_exception(str)) {
            jerry_char_t out[256];
            jerry_size_t n = jerry_string_to_buffer(str, JERRY_ENCODING_UTF8, out, sizeof(out) - 1);
            out[n] = '\0';
            repl_puts((char *)out);
            repl_putc('\n');
        }
        jerry_value_free(str);
        jerry_value_free(res);
    }
}
