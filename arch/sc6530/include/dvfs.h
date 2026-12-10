#pragma once
#include <stdint.h>
#include "common.h"
#define SC6530_CLK_MCU_REG  MEM4(0x8b000040u)
extern uint32_t g_cpu_fast_clk; /* 1 = 208 MHz, 3 = 156 MHz, 2 = 104 MHz */

void dvfs_init(void);

void dvfs_set_idle_26mhz(void);

void dvfs_set_fast(void);
