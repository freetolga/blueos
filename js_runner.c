#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include "jerryscript.h"

/* Kendi cikti fonksiyonun (printf / lcd_printf) */
extern int printf(const char *fmt, ...);

#define JS_MAX_FILE_SIZE (64u * 1024u) /* 64 KB statik betik tamponu */
static jerry_char_t js_src_buf[JS_MAX_FILE_SIZE];

static void print_jerry_val(jerry_value_t val) {
    jerry_value_t str = jerry_value_to_string(val);
    if (!jerry_value_is_exception(str)) {
        jerry_char_t buf[128];
        jerry_size_t sz = jerry_string_to_buffer(str, JERRY_ENCODING_UTF8,
                                                 buf, sizeof(buf) - 1);
        buf[sz] = '\0';
        printf("%s", (const char *)buf);
    }
    jerry_value_free(str);
}

static jerry_value_t js_print_handler(const jerry_call_info_t *call_info_p,
                                      const jerry_value_t args_p[],
                                      const jerry_length_t args_cnt) {
    (void)call_info_p;
    for (jerry_length_t i = 0; i < args_cnt; i++) {
        if (i > 0) printf(" ");
        print_jerry_val(args_p[i]);
    }
    printf("\n");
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

int js_run_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        printf("JS: dosya acilamadi: %s\n", path);
        return -1;
    }

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (fsize <= 0 || (size_t)fsize > JS_MAX_FILE_SIZE) {
        printf("JS: gecersiz dosya boyutu (%ld)\n", fsize);
        fclose(f);
        return -1;
    }

    /* libc_server tek seferde max 16 KB (TEMP_BUF_LEN) gonderir; parca parca oku */
    size_t total = 0;
    while (total < (size_t)fsize) {
        size_t chunk = (size_t)fsize - total;
        if (chunk > 4096) chunk = 4096;
        size_t n = fread(js_src_buf + total, 1, chunk, f);
        if (n == 0) break;
        total += n;
    }
    fclose(f);

    jerry_init(JERRY_INIT_EMPTY);
    register_print();

    jerry_value_t res = jerry_eval(js_src_buf, total, JERRY_PARSE_NO_OPTS);
    int ret = 0;

    if (jerry_value_is_exception(res)) {
        jerry_value_t err = jerry_exception_value(res, true);
        printf("JS ERR: ");
        print_jerry_val(err);
        printf("\n");
        jerry_value_free(err);
        ret = -1;
    } else {
        jerry_value_free(res);
    }

    jerry_cleanup();
    return ret;
}
