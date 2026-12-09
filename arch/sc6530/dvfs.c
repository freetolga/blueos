#define SC6530_CLK_CFG_REG (*(volatile uint32_t *)0x8b000040u)

typedef enum {
    CPU_FREQ_26MHZ  = 0, /* 00: 26 MHz  */
    CPU_FREQ_208MHZ = 1, /* 01: 208 MHz */
    CPU_FREQ_104MHZ = 2, /* 10: 104 MHz */
    CPU_FREQ_156MHZ = 3  /* 11: 156 MHz */
} cpu_freq_t;

static volatile cpu_freq_t g_cpu_freq = CPU_FREQ_208MHZ;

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
