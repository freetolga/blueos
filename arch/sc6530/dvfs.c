#include "dvfs.h"
void dvfs_init(void) {
    uint32_t cur = SC6530_CLK_MCU_REG & 3u;
    if (cur != 0u) {
        g_cpu_fast_clk = cur;
    }
}

void dvfs_set_idle_26mhz(void) {
    uint32_t r = SC6530_CLK_MCU_REG;
    if ((r & 3u) != 0u) {
        SC6530_CLK_MCU_REG = (r & ~3u); /* 0 = 26 MHz XTAL */
    }
}

void dvfs_set_fast(void) {
    uint32_t r = SC6530_CLK_MCU_REG;
    if ((r & 3u) != g_cpu_fast_clk) {
        SC6530_CLK_MCU_REG = (r & ~3u) | g_cpu_fast_clk;
    }
}
