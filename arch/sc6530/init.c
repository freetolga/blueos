#include <stdlib.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "arch.h"
#include "lcd.h"
#include "keypad.h"
#include "kernel.h"

#define SC6530_CLK_CFG_REG (*(volatile uint32_t *)0x8b000040u)
extern void dvfs_set_idle_26mhz(void);
extern void dvfs_set_fast(void);

typedef enum {
    CPU_FREQ_26MHZ  = 0, /* 00: 26 MHz  */
    CPU_FREQ_208MHZ = 1, /* 01: 208 MHz */
    CPU_FREQ_104MHZ = 2, /* 10: 104 MHz */
    CPU_FREQ_156MHZ = 3  /* 11: 156 MHz */
} cpu_freq_t;

volatile cpu_freq_t g_cpu_freq = CPU_FREQ_208MHZ;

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
    uint32_t zero = 0;

    dvfs_set_idle_26mhz();

    /* ARM926EJ-S Wait For Interrupt (WFI) */
    cpu_wfi();
}

void mmu_init(void) {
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

void vTaskRefresh(void *pvParameters) {
    (void)pvParameters;
    /* Acilis ekranini bir kez bas */
    if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
    sys_start_refresh();
    if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
    lcd_wait_done_irq();

    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
        sys_start_refresh();
        if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);

        lcd_wait_done_irq();
    }
}

void clean_input_box(char *input_box, int n) {
    for (int i = 0; i < n; i++) {
        input_box[i] = '\n';
    }
}

char key_wraparound(const char *key_chars, int *i, int max) {
    int n = *i;
    if (n < 0 || n >= max)
        n = 0;
    char c = key_chars[n];
    *i = (n + 1) % max;
    return c;
}

void lcd_backspace(void) {
    if (con.cx >= FONT_ADVANCE_X) {
        con.cx -= FONT_ADVANCE_X;
    } else if (con.cy >= FONT_GLYPH_H) {
        con.cy -= FONT_GLYPH_H;
        con.cx = (con.w / FONT_ADVANCE_X - 1) * FONT_ADVANCE_X;
    } else {
        return;
    }
    fill_rect_rgb565(con.cx, con.cy, FONT_ADVANCE_X, FONT_GLYPH_H, con.bg);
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

void arch_init(void) {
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
    lcd_appinit();
    lcd_printf("BlueOS v0.0.1\n");
    lcd_mutex = xSemaphoreCreateMutex();
    keypad_mutex = xSemaphoreCreateMutex();
    keypad_irq_init();
    TaskHandle_t refresh_handle = NULL;
    xTaskCreate(vTaskKeypad,  "key",   512, NULL, tskIDLE_PRIORITY + 3, NULL);
    xTaskCreate(vTaskRefresh, "vsync", 512, NULL, tskIDLE_PRIORITY + 3, &refresh_handle);
    lcd_irq_init(refresh_handle);
}


