#pragma once
#include <stdint.h>
#include <stdio.h>
#include "keypad.h"
#include "lcd.h"

__attribute__((format(printf, 1, 2)))
int lcd_printf(const char *fmt, ...);

void lcd_putc(char c);
void arch_init(void);

#define CHIPRAM_ADDR 0x40000000
#define FIRMWARE_SIZE (4 << 20)
#define FPBIN_DIR "fpbin/"

typedef volatile struct {
	uint32_t ctrl, disp_size, lcm_start, lcm_size;
	uint32_t bg_color, fifo_status, sync_delay, dummy[1];
	struct { // 0x20
		uint32_t ctrl, y_base_addr, uv_base_addr, size_xy;
		uint32_t pitch, disp_xy, dummy[6];
	} img;
	struct { // 0x50, 0x80, 0xb0
		uint32_t ctrl, base_addr, alpha_base_addr, size_xy;
		uint32_t pitch, disp_xy, alpha, grey_rgb;
		uint32_t ck, dummy[3];
	} ocd1, ocd2, ocd3;
	struct { // 0x80
		uint32_t ctrl, base_addr, start_xy, size_xy;
		uint32_t pitch, dummy[3];
	} cap;
	struct { // 0x100
		uint32_t ctrl, contrast, saturation, brightness;
	} y2r;
	struct { // 0x110
		uint32_t en, clr, status, raw;
	} irq;
} lcdc_base_t;

/* from assembly code */ 
void enable_mmu(uint32_t *table, uint32_t domain);
void set_cpsr_c(uint32_t a);

int sys_lzma_decode(const uint8_t *src, unsigned src_size,
		uint8_t *dst, unsigned dst_size);
void scan_firmware(intptr_t fw_addr);
uint32_t sys_timer_ms(void);
void sys_wait_ms(uint32_t delay);
void sys_wait_us(uint32_t delay);
void sys_wait_clk(uint32_t delay);
int sys_getkeymap(uint8_t *dest);

uint32_t adi_read(uint32_t addr);
void adi_write(uint32_t addr, uint32_t val);
void sys_init(void);
void sys_start(void);
int sys_event(int *rkey);
void sys_brightness(unsigned val);
void sys_framebuffer(volatile void *base);
void sys_start_refresh(void);
void sys_wait_refresh(void);
__attribute__((noreturn))
void sys_exit(void);
__attribute__((noreturn))
#define SYS_RESET_DELAY (0x8000 / 2) /* 0.5 sec */
void sys_wdg_reset(unsigned val);

void invalidate_icache(void);
void clean_dcache(void);
void clean_dcache_range(void *start, void *end);
void clean_invalidate_dcache(void);
void clean_invalidate_dcache_range(void *start, void *end);

// extern

extern struct sys_data {
	short *keymap_addr;
	uint32_t chip_id;
	struct sys_display { uint16_t w1, h1, w2, h2; } display;
	uint16_t keytrn[2][64]; // must be aligned by 4
	uint8_t brightness, init_done;
	uint8_t keyrows, keycols, keyflags;
	uint8_t scaler;
	/* rotate = key << 4 | screen */
	uint8_t rotate, lcd_cs;
	uint8_t spi_mode;
	int8_t charge;
	uint8_t gpio_init;
	uint8_t bl_gpio;
	uint8_t page_reset;
	uint16_t mac;
	uint32_t spi;
	uint32_t lcd_id;
	uint8_t *framebuf;
	uint8_t user[4];
} sys_data;

// appinit

void keytrn_init(void);
void lcd_appinit(void);
extern void sys_prep_vectors(uint32_t *ttb);
extern void sys_set_handlers(void);
void *sbrk(ptrdiff_t incr);
void _debug_msg(const char *msg);
static int uart_putc(char c, FILE *file);
int *__errno(void);
extern char __heap_start[];
extern char __heap_end[];
extern uintptr_t heap_ptr;
extern int g_errno ;
extern FILE *const stdin ;
extern FILE *const stdout;
extern FILE *const stderr;
