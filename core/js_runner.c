#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "sdio.h"
#include "microfat.h"
#include "jerryscript.h"
#include "js_native_api.h"

extern void repl_puts(char *s);
extern void repl_putc(char c);
extern int lcd_printf(const char *fmt, ...);

static fatdata_t g_fat;
static bool g_sd_ready = false;

static uint8_t g_sd_sec_buf[1024] __attribute__((aligned(32)));

uint8_t *fat_read_sec(fatdata_t *x, uint8_t *buf, uint32_t sector) {
    lcd_printf("rd=%lu\n", (unsigned long)sector);
    if (buf == x->buf && x->buf_pos == sector) {
        return buf;
    }
    int r = sdio_read_block(sector, buf);
    if (r != 0) {
        lcd_printf("sd_rd(%lu)=%d\n", (unsigned long)sector, r);
        if (buf == x->buf) x->buf_pos = ~0u;
        return NULL;
    }
    if (buf == x->buf) {
        x->buf_pos = sector;
    }
    return buf;
}

bool sd_mount(void) {
    sdio_init();
    int r1 = sdcard_init();
    lcd_printf("sd_init=%d\n", r1);
    if (r1 != 0) {
        g_sd_ready = false;
        return false;
    }
    memset(&g_fat, 0, sizeof(g_fat));
    g_fat.buf = g_sd_sec_buf;
    if (sdio_read_block(0, g_sd_sec_buf) == 0) {
        for (int i = 0; i < 4; ++i) {
            uint8_t *p = g_sd_sec_buf + 0x1be + (i << 4);
            uint32_t lba = *(uint16_t *)(p + 8) | ((uint32_t)*(uint16_t *)(p + 10) << 16);
            uint32_t sz  = *(uint16_t *)(p + 12) | ((uint32_t)*(uint16_t *)(p + 14) << 16);
            lcd_printf("p%d: t=%02x lba=%lu sz=%lu\n", i, p[4], (unsigned long)lba, (unsigned long)sz);
        }
    }

    int r2 = fat_init(&g_fat, 0);
    lcd_printf("fat_init=%d\n", r2);
    if (r2 != 0) {
        g_sd_ready = false;
        return false;
    }
    g_sd_ready = true;
    return true;
}

int js_run_file(const char *path) {
    if (!g_sd_ready && !sd_mount()) {
        repl_puts("SD: kart yok veya okunamadi\n");
        return -1;
    }

    fat_entry_t *ent = fat_find_path(&g_fat, path);
    if (!ent || (ent->entry.attr & FAT_ATTR_DIR)) {
        repl_puts("SD: dosya bulunamadi\n");
        return -1;
    }

    uint32_t size = ent->entry.size;
    if (size == 0 || size > (256u * 1024u)) {
        repl_puts("SD: gecersiz dosya boyutu\n");
        return -1;
    }

    uint32_t alloc_size = (size + 511u) & ~511u;
    uint8_t *buf = malloc(alloc_size + 1u);
    if (!buf) {
        repl_puts("SD: bellek yetersiz\n");
        return -1;
    }

    uint32_t clust = fat_entry_clust(ent);
    if (fat_read_simple(&g_fat, clust, buf, size) < size) {
        free(buf);
        repl_puts("SD: okuma hatasi\n");
        return -1;
    }
    buf[size] = '\0';

    js_native_set_app_active(true);
    jerry_value_t res = jerry_eval((const jerry_char_t *)buf, size, JERRY_PARSE_NO_OPTS);
    js_native_set_app_active(false);
    free(buf);

    if (jerry_value_is_error(res)) {
        res = jerry_get_value_from_error(res, true);
        repl_puts("JS Err: ");
    }

    jerry_value_t str = jerry_value_to_string(res);
    if (!jerry_value_is_error(str)) {
        jerry_char_t out[256];
        jerry_size_t n = jerry_string_to_utf8_char_buffer(str, out, sizeof(out) - 1);
        out[n] = '\0';
        if (n > 0 && strcmp((char *)out, "undefined") != 0) {
            repl_puts((char *)out);
            repl_putc('\n');
        }
    }

    jerry_release_value(str);
    jerry_release_value(res);
    return 0;
}

/* JerryScript icinden: load("test.js") */
static jerry_value_t js_load_handler(const jerry_value_t func_obj,
                                     const jerry_value_t this_val,
                                     const jerry_value_t args_p[],
                                     const jerry_length_t args_cnt) {
    (void)func_obj;
    (void)this_val;
    if (args_cnt < 1 || !jerry_value_is_string(args_p[0])) {
        return jerry_create_error(JERRY_ERROR_TYPE, (const jerry_char_t *)"load(\"dosya.js\")");
    }

    jerry_char_t path[128];
    jerry_size_t n = jerry_string_to_utf8_char_buffer(args_p[0], path, sizeof(path) - 1);
    path[n] = '\0';

    return jerry_create_boolean(js_run_file((const char *)path) == 0);
}

/* microfat FAT_WRITE icin sektor yazma koprusu */
#if FAT_WRITE

uint8_t *fat_write_sec(fatdata_t *x, uint8_t *buf, uint32_t sector) {
    (void)x;
    if (sdio_write_block(sector, buf) != 0) {
        return NULL;
    }
    return buf;
}

int js_save_file(const char *path, const char *data, uint32_t len) {
    if (!g_sd_ready && !sd_mount()) {
        repl_puts("SD: kart yok veya okunamadi\n");
        return -1;
    }

    fat_entry_t *existing = fat_find_path(&g_fat, path);
    if (existing) {
        if (existing->entry.attr & FAT_ATTR_DIR) {
            repl_puts("SD: hedef bir klasor\n");
            return -1;
        }
        fat_delete_entry(&g_fat, existing);
    }

    const char *slash = strrchr(path, '/');
    unsigned dir_clust;
    const char *fname;
    if (!slash) {
        dir_clust = g_fat.curdir;
        fname = path;
    } else if (slash == path) {
        dir_clust = g_fat.root;
        fname = path + 1;
    } else {
        size_t dlen = (size_t)(slash - path);
        if (dlen == 0 || dlen >= 128) return -1;
        char dirpath[128];
        memcpy(dirpath, path, dlen);
        dirpath[dlen] = '\0';
        dir_clust = fat_dir_clust(&g_fat, dirpath);
        fname = slash + 1;
    }

    if (!dir_clust || !fname[0]) {
        repl_puts("SD: gecersiz yol\n");
        return -1;
    }

    fat_entry_t *ent = fat_create_name(&g_fat, dir_clust, fname);
    if (!ent) {
        repl_puts("SD: dosya olusturulamadi (8.3 isim kontrol et)\n");
        return -1;
    }

    uint32_t sec_per_clust = g_fat.csize;
    uint32_t cur_clust = 0, prev_clust = 0;
    uint32_t offset = 0;
    uint8_t sec_buf[512] __attribute__((aligned(32)));

    while (offset < len) {
        uint32_t start = 0;
        cur_clust = fat_alloc_clust(&g_fat, prev_clust, &start);
        if (cur_clust == FAT_CLUST_ERR || (cur_clust - 2u) >= g_fat.cnum) {
            repl_puts("SD: cluster ayrilamadi\n");
            return -1;
        }
        if (offset == 0) {
            ent->entry.clust_hi = (uint16_t)(cur_clust >> 16);
            ent->entry.clust_lo = (uint16_t)(cur_clust & 0xFFFFu);
            g_fat.flags |= FAT_FLUSH_BUF1;
        }
        prev_clust = cur_clust;

        uint32_t spos = ((cur_clust - 2u) << g_fat.csh) + g_fat.data_seg;
        for (uint32_t s = 0; s < sec_per_clust && offset < len; s++) {
            uint32_t chunk = len - offset;
            if (chunk > 512u) chunk = 512u;
            memset(sec_buf, 0, sizeof(sec_buf));
            memcpy(sec_buf, data + offset, chunk);
            if (!fat_write_sec(&g_fat, sec_buf, spos + s)) {
                repl_puts("SD: yazma hatasi\n");
                return -1;
            }
            offset += chunk;
        }
    }

    ent->entry.size = len;
    g_fat.flags |= FAT_FLUSH_BUF1;
    fat_flush_buf1(&g_fat);
    fat_flush_buf2(&g_fat);
    return 0;
}

/* JS: save("test.js", "1 + 2") */
static jerry_value_t js_save_handler(const jerry_value_t func_obj,
                                     const jerry_value_t this_val,
                                     const jerry_value_t args_p[],
                                     const jerry_length_t args_cnt) {
    (void)func_obj;
    (void)this_val;
    if (args_cnt < 2 || !jerry_value_is_string(args_p[0]) || !jerry_value_is_string(args_p[1])) {
        return jerry_create_error(JERRY_ERROR_TYPE, (const jerry_char_t *)"save(\"dosya.js\", \"kod\")");
    }

    jerry_char_t path[128];
    jerry_size_t plen = jerry_string_to_utf8_char_buffer(args_p[0], path, sizeof(path) - 1);
    path[plen] = '\0';

    jerry_size_t dlen = jerry_get_utf8_string_size(args_p[1]);
    char *code = malloc(dlen + 1u);
    if (!code) {
        return jerry_create_error(JERRY_ERROR_COMMON, (const jerry_char_t *)"bellek yetersiz");
    }
    jerry_size_t actual = jerry_string_to_utf8_char_buffer(args_p[1], (jerry_char_t *)code, dlen);
    code[actual] = '\0';

    int ok = js_save_file((const char *)path, code, (uint32_t)actual);
    free(code);
    return jerry_create_boolean(ok == 0);
}
#endif

void js_fs_register(void) {
    jerry_value_t global = jerry_get_global_object();

    jerry_value_t prop = jerry_create_string((const jerry_char_t *)"load");
    jerry_value_t func = jerry_create_external_function(js_load_handler);
    jerry_value_t res  = jerry_set_property(global, prop, func);
    jerry_release_value(res);
    jerry_release_value(func);
    jerry_release_value(prop);

#if FAT_WRITE
    prop = jerry_create_string((const jerry_char_t *)"save");
    func = jerry_create_external_function(js_save_handler);
    res  = jerry_set_property(global, prop, func);
    jerry_release_value(res);
    jerry_release_value(func);
    jerry_release_value(prop);
#endif

    jerry_release_value(global);
}
