@ -*- tab-width: 8 -*-
	.arch armv5te
	.syntax unified

	.section .text._start, "ax", %progbits
	.p2align 2
	.code 32
	.global _start
	.global _exit
	.type _start, %function

_start:
	/* 1. ICache gecersiz kil, MMU/DCache kapat, ICache + High Vectors (0xFFFF0000) ac */
	mov	r0, #0
	mcr	p15, #0, r0, c7, c5, #0		/* Invalidate ICache */
	mrc	p15, #0, r0, c1, c0, #0		/* Read SCTLR */
	bic	r0, r0, #0x0005			/* MMU (0) + DCache (2) kapat */
	bic	r0, r0, #0x0100			/* System protection (8) temizle */
	orr	r0, r0, #0x0002			/* Alignment fault (1) ac */
	orr	r0, r0, #0x3200			/* High vectors (13) + ICache (12) + ROM prot (9) */
	mcr	p15, #0, r0, c1, c0, #0		/* Write SCTLR */

	/* 2. SYS moduna gec (IRQ/FIQ kapali) ve IRAM stack kur */
	msr	CPSR_c, #0xdf
	ldr	sp, =__stack_bottom
	bic	sp, sp, #7			/* ARM EABI 8-byte hizalama */

	/* 3. .bss bolumunu sifirla */
	ldr	r0, =__bss_start
	ldr	r1, =__bss_end
	mov	r2, #0
1:
	cmp	r0, r1
	strlo	r2, [r0], #4
	blo	1b

	/* 4. .init_array kurucularini (picolibc / constructor) calistir */
	ldr	r4, =__init_array_start
	ldr	r5, =__init_array_end
2:
	cmp	r4, r5
	bhs	3f
	ldr	r0, [r4], #4
	blx	r0
	b	2b

	/* 5. main(0, NULL) cagir */
3:
	mov	r0, #0				/* argc = 0 */
	mov	r1, #0				/* argv = NULL */
	blx	main

	/* main donerse sistemi kilitle */
_exit:
4:
	b	4b

	.ltorg
