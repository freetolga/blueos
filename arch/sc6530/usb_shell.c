#include "usb_shell.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "usbio.h"


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>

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
extern int js_save_file(const char *path, const char *data, uint32_t len);

int usb_rx_byte(uint8_t *out, uint32_t timeout_ms) {
    TickType_t start = xTaskGetTickCount();
    TickType_t limit = pdMS_TO_TICKS(timeout_ms);

    for (;;) {
        int ch = usb_getchar(USB_NOWAIT);
        if (ch >= 0) {
            *out = (uint8_t)ch;
            return 1;
        }
        if ((xTaskGetTickCount() - start) >= limit) {
            return 0;
        }
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

void usb_tx_buf(const void *data, size_t len) {
    usb_write(data, (unsigned)len);
}

static void usb_printf(const char *fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) {
        if ((size_t)n >= sizeof(buf)) n = (int)sizeof(buf) - 1;
        usb_tx_buf(buf, (size_t)n);
    }
}

static size_t usb_readline(char *buf, size_t max_len) {
    size_t len = 0;
    for (;;) {
        uint8_t ch;
        if (usb_rx_byte(&ch, 100) <= 0) {
            continue;
        }
        if (ch == '\r' || ch == '\n') {
            usb_tx_buf("\r\n", 2);
            break;
        }
        if ((ch == '\b' || ch == 0x7F) && len > 0) {
            len--;
            usb_tx_buf("\b \b", 3);
            continue;
        }
        if (ch >= 0x20 && len + 1 < max_len) {
            buf[len++] = (char)ch;
            usb_tx_buf(&ch, 1);
        }
    }
    buf[len] = '\0';
    return len;
}

static void cmd_peek(const char *arg) {
    uint32_t addr = (uint32_t)strtoul(arg, NULL, 16);
    uint32_t val  = *(volatile uint32_t *)(uintptr_t)(addr & ~3u);
    usb_printf("0x%08lX: 0x%08lX\r\n",
               (unsigned long)(addr & ~3u), (unsigned long)val);
}

static void cmd_poke(const char *arg1, const char *arg2) {
    uint32_t addr = (uint32_t)strtoul(arg1, NULL, 16) & ~3u;
    uint32_t val  = (uint32_t)strtoul(arg2, NULL, 16);
    *(volatile uint32_t *)(uintptr_t)addr = val;
    uint32_t rd = *(volatile uint32_t *)(uintptr_t)addr;
    usb_printf("0x%08lX <= 0x%08lX (readback=0x%08lX)\r\n",
               (unsigned long)addr, (unsigned long)val, (unsigned long)rd);
}

static void cmd_dump(const char *arg1, const char *arg2) {
    uint32_t addr = (uint32_t)strtoul(arg1, NULL, 16);
    uint32_t len  = (uint32_t)strtoul(arg2, NULL, 0);
    if (len == 0) len = 64;
    if (len > 4096) len = 4096;

    const volatile uint8_t *p = (const volatile uint8_t *)(uintptr_t)addr;
    for (uint32_t i = 0; i < len; i += 16) {
        usb_printf("%08lX: ", (unsigned long)(addr + i));
        for (uint32_t j = 0; j < 16; j++) {
            if (i + j < len) usb_printf("%02X ", p[i + j]);
            else             usb_printf("   ");
        }
        usb_printf(" |");
        for (uint32_t j = 0; j < 16 && i + j < len; j++) {
            uint8_t c = p[i + j];
            char out = (c >= 32 && c < 127) ? (char)c : '.';
            usb_tx_buf(&out, 1);
        }
        usb_printf("|\r\n");
    }
}

static void cmd_screenshot(void) {
    if (!con.fb || con.w == 0 || con.h == 0) {
        usb_printf("ERR: fb yok\r\n");
        return;
    }
    size_t total = (size_t)con.w * con.h * 2u;
    usb_printf("SS %u %u %lu\r\n", con.w, con.h, (unsigned long)total);

    if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
    const uint8_t *p = con.fb;
    size_t sent = 0;
    while (sent < total) {
        size_t chunk = total - sent;
        if (chunk > 512) chunk = 512;
        usb_tx_buf(p + sent, chunk);
        sent += chunk;
    }
    if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
    usb_printf("\r\nOK\r\n");
}

static void cmd_sideload(const char *path, const char *len_str) {
    uint32_t len = (uint32_t)strtoul(len_str, NULL, 0);
    if (len == 0 || len > (256u * 1024u)) {
        usb_printf("ERR: gecersiz boyut (1..262144)\r\n");
        return;
    }
    char *buf = malloc(len);
    if (!buf) {
        usb_printf("ERR: bellek yetersiz\r\n");
        return;
    }

    usb_printf("READY %lu\r\n", (unsigned long)len);
    uint32_t got = 0;
    while (got < len) {
        uint8_t b;
        if (usb_rx_byte(&b, 5000) <= 0) {
            usb_printf("ERR: timeout (%lu/%lu)\r\n",
                       (unsigned long)got, (unsigned long)len);
            free(buf);
            return;
        }
        buf[got++] = (char)b;
    }

    int rc = js_save_file(path, buf, len);
    free(buf);
    usb_printf(rc == 0 ? "OK saved %s\r\n" : "ERR save failed\r\n", path);
}

static void cmd_live(const char *addr_str, const char *ms_str, const char *cnt_str) {
    uint32_t addr  = (uint32_t)strtoul(addr_str, NULL, 16) & ~3u;
    uint32_t ms    = (uint32_t)strtoul(ms_str, NULL, 0);
    uint32_t count = cnt_str ? (uint32_t)strtoul(cnt_str, NULL, 0) : 0;
    if (ms < 10) ms = 10;

    usb_printf("LIVE 0x%08lX every %lu ms (herhangi bir tusla durdur)\r\n",
               (unsigned long)addr, (unsigned long)ms);

    uint32_t n = 0;
    for (;;) {
        uint32_t tick = (uint32_t)xTaskGetTickCount();
        uint32_t val  = *(volatile uint32_t *)(uintptr_t)addr;
        usb_printf("[%10lu] 0x%08lX = 0x%08lX\r\n",
                   (unsigned long)tick, (unsigned long)addr, (unsigned long)val);

        n++;
        if (count > 0 && n >= count) break;

        uint8_t dummy;
        if (usb_rx_byte(&dummy, ms) > 0) {
            break; /* Kullanici durdurdu */
        }
    }
    usb_printf("LIVE END\r\n");
}

void vTaskUsbShell(void *pvParameters) {
    (void)pvParameters;
    char line[160];

    usb_printf("\r\nBlueOS USB Shell hazir. Komutlar icin 'help'\r\n");

    for (;;) {
        usb_printf("blue> ");
        if (usb_readline(line, sizeof(line)) == 0) continue;

        char *cmd = strtok(line, " \t");
        if (!cmd) continue;

        if (strcmp(cmd, "help") == 0) {
            usb_printf("peek <hex_addr>\r\n"
                       "poke <hex_addr> <hex_val>\r\n"
                       "dump <hex_addr> <len>\r\n"
                       "sideload <path> <len>\r\n"
                       "ss (raw RGB565 screenshot)\r\n"
                       "live <hex_addr> <ms> [count]\r\n"
                       "ticks\r\n");
        } else if (strcmp(cmd, "ticks") == 0) {
            usb_printf("ticks=%lu\r\n", (unsigned long)xTaskGetTickCount());
        } else if (strcmp(cmd, "peek") == 0) {
            char *a1 = strtok(NULL, " \t");
            if (a1) cmd_peek(a1);
            else usb_printf("kullanim: peek <hex_addr>\r\n");
        } else if (strcmp(cmd, "poke") == 0) {
            char *a1 = strtok(NULL, " \t");
            char *a2 = strtok(NULL, " \t");
            if (a1 && a2) cmd_poke(a1, a2);
            else usb_printf("kullanim: poke <hex_addr> <hex_val>\r\n");
        } else if (strcmp(cmd, "dump") == 0) {
            char *a1 = strtok(NULL, " \t");
            char *a2 = strtok(NULL, " \t");
            if (a1) cmd_dump(a1, a2 ? a2 : "64");
            else usb_printf("kullanim: dump <hex_addr> [len]\r\n");
        } else if (strcmp(cmd, "ss") == 0) {
            cmd_screenshot();
        } else if (strcmp(cmd, "sideload") == 0) {
            char *a1 = strtok(NULL, " \t");
            char *a2 = strtok(NULL, " \t");
            if (a1 && a2) cmd_sideload(a1, a2);
            else usb_printf("kullanim: sideload <path> <len>\r\n");
        } else if (strcmp(cmd, "live") == 0) {
            char *a1 = strtok(NULL, " \t");
            char *a2 = strtok(NULL, " \t");
            char *a3 = strtok(NULL, " \t");
            if (a1 && a2) cmd_live(a1, a2, a3);
            else usb_printf("kullanim: live <hex_addr> <ms> [count]\r\n");
        } else {
            usb_printf("bilinmeyen komut: %s\r\n", cmd);
        }
    }
}
