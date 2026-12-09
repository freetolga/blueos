@ -*- tab-width: 8 -*-
	.arch armv5te
	.syntax unified

@ -*- tab-width: 8 -*-
	.arch armv5te
	.syntax unified

.macro CODE16_FN name
	.section .text.\name, "ax", %progbits
	.p2align 1
	.code 16
	.type \name, %function
	.global \name
	.thumb_func
\name:
.endm

.macro CODE32_FN name
	.section .text.\name, "ax", %progbits
	.p2align 2
	.code 32
	.type \name, %function
	.global \name
\name:
.endm

CODE32_FN sys_wait_clk
1:	subs	r0, #4	// 1
	bhi	1b	// 3
	bx	lr

CODE32_FN set_mode_sp
	msr	CPSR_c, r0
	mov	sp, r1
	msr	CPSR_c, #0xdf // SYS mode
	bx	lr

CODE32_FN int_vectors
1:	b	1b // reset
1:	b	6f // undefined
1:	b	7f // swi
1:	b	5f // prefetch
1:	b	4f // data
1:	b	1b // reserved
	b	8f // irq
1:	b	1b // fiq

3:	.long 0xffff0000
	.long 0xffff0000
	.long 0xffff0000

2:	sub	lr, #4
	push	{r0-r3,r12,lr}
	ldr	lr, 3b
	blx	lr
	ldm	sp!, {r0-r3,r12,pc}^

4:	sub	lr, #8
	push	{r0-r3,r12,lr}
	mov	r2, lr
	ldr	lr, 3b + 4
	mrc	p15, #0, r0, c5, c0, #0 // read DFSR
	mrc	p15, #0, r1, c6, c0, #0 // read FAR
	// r0 bit 8 is always zero
	blx	lr
	ldm	sp!, {r0-r3,r12,pc}^

5:	sub	lr, #4
	push	{r0-r3,r12,lr}
	mov	r2, lr
	ldr	lr, 3b + 4
	mrc	p15, #0, r0, c5, c0, #1 // read IFSR
	orr	r0, #0x100
	mov	r1, r2
	blx	lr
	ldm	sp!, {r0-r3,r12,pc}^

6:	push	{r0-r3,r12,lr}
	sub	r0, lr, #4
	ldr	lr, 3b + 8
	blx	lr
	ldm	sp!, {r0-r3,r12,pc}^

7:	ldr	pc, =vPortYieldProcessor
8:	ldr	pc, =vPortIRQHandler
	.ltorg

	.global int_vectors_end
int_vectors_end:

CODE32_FN enable_mmu
	mcr	p15, #0, r0, c2, c0, #0
	mcr	p15, #0, r1, c3, c0, #0 // Domain Access Control Register
	mov	r0, #0
	mcr	p15, #0, r0, c7, c6, #0 // Invalidate DCache
	mrc	p15, #0, r0, c1, c0, #0 // Read Control Register
	orr	r0, #5
	mcr	p15, #0, r0, c1, c0, #0 // Write Control Register
	bx	lr

CODE32_FN invalidate_tlb
	mov	r0, #0
	mcr	p15, #0, r0, c8, c7, #0
	bx	lr

CODE32_FN invalidate_tlb_mva
	mcr	p15, #0, r0, c8, c7, #1
	bx	lr

CODE32_FN invalidate_icache
	mov	r0, #0
	mcr	p15, #0, r0, c7, c5, #0
	bx	lr

CODE32_FN clean_dcache
	// clean entire dcache using test and clean
	// apsr_nzcv == r15 (Clang doesn't understand r15)
1:	mrc	p15, #0, apsr_nzcv, c7, c10, #3
	bne	1b
	mov	r0, #0
	mcr	p15, #0, r0, c7, c10, #4 // drain write buffer
	bx	lr

CODE32_FN clean_invalidate_dcache
	// clean and invalidate entire dcache
1:	mrc	p15, #0, apsr_nzcv, c7, c14, #3
	bne	1b
	mov	r0, #0
	mcr	p15, #0, r0, c7, c10, #4 // drain write buffer
	bx	lr

CODE32_FN clean_invalidate_dcache_range
	bic	r0, #0x1f
	// clean and invalidate dcache entry (MVA)
1:	mcr	p15, #0, r0, c7, c14, #1
	add	r0, #0x20
	cmp	r0, r1
	blo	1b
	mov	r0, #0
	mcr	p15, #0, r0, c7, c10, #4 // drain write buffer
	bx	lr

CODE32_FN cpu_wfi
	mov	r0, #0
	mcr	p15, #0, r0, c7, c0, #4	/* ARM926EJ-S Wait For Interrupt */
	bx	lr

CODE32_FN __gnu_thumb1_case_uqi
	bic	r12, lr, #1
	ldrb	r12, [r12, r0]
	add	lr, lr, r12, lsl #1
	bx	lr

CODE32_FN __gnu_thumb1_case_sqi
	bic	r12, lr, #1
	ldrsb	r12, [r12, r0]
	add	lr, lr, r12, lsl #1
	bx	lr

CODE32_FN __gnu_thumb1_case_uhi
	add	r12, r0, lr, lsr #1
	ldrh	r12, [r12, r12]
	add	lr, lr, r12, lsl #1
	bx	lr

CODE32_FN __gnu_thumb1_case_shi
	add	r12, r0, lr, lsr #1
	ldrsh	r12, [r12, r12]
	add	lr, lr, r12, lsl #1
	bx	lr

CODE32_FN __gnu_thumb1_case_si
	add	r12, lr, #2
	and	r12, #-4
	ldr	lr, [r12, r0, lsl #2]
	add	r12, #1
	add	lr, r12
	bx	lr

CODE32_FN sc6531da_init_smc_asm
	push	{r4-r7,lr}
	// sc6531da_init_smc_1
	adr	r6, 1f
	ldmia	r6!, {r0-r3,r5}

	mov	r7, #0x20000000
	mov	r4, #0
	str	r0, [r7]
	mov	r0, #0x10
	str	r4, [r7, #0x20]
	str	r4, [r7, #0x24]
	str	r0, [r7, #4]
	str	r1, [r7, #0x50]
	str	r2, [r7, #0x54]
	str	r3, [r7, #0x58]
	str	r4, [r7, #0x5c]

	// psram
	ldr	r5, [r5]
	ands	r5, #1
	movne	r5, #0x30000000
	orr	r5, #0x04000000

	ldmia	r6!, {r1-r3}

	ldr	r0, [r7, #0x50]
	orr	r0, #0x20000
	str	r0, [r7, #0x50]
	strh	r4, [r5, r1]
	bl	2f
	strh	r4, [r5, r2]
	bl	2f
	ldr	r0, [r7, #0x50]
	bic	r0, #0x20000
	str	r0, [r7, #0x50]
	bl	2f

	mov	r1, #0x24
4:	ldr	r0, [r7, r1]
	orr	r0, r3
	str	r0, [r7, r1]
	add	r1, #4
	cmp	r1, #0x38
	bls	4b

	// smc08, smc00, smc20, smc24, smc04
	ldmia	r6!, {r0-r3,r5}
	str	r0, [r7, #8]
	ldr	r0, [r7, #8]
	bic	r0, #0x100
	str	r0, [r7, #8]
	str	r1, [r7]
	ldr	r0, [r7, #0x20]
	orr	r2, r0
	str	r2, [r7, #0x20]
	ldr	r0, [r7, #0x24]
	orr	r3, r0
	str	r3, [r7, #0x24]
	str	r5, [r7, #4]

	ldmia	r6!, {r0-r3}
	str	r0, [r7, #0x50]
	str	r1, [r7, #0x54]
	str	r2, [r7, #0x58]
	str	r3, [r7, #0x5c]

	ldr	r0, [r7]
	bic	r0, #0x100
	str	r0, [r7]
	mov	r0, #100
	bl	3f

	pop	{r4-r7,pc}

2:	mov	r0, #10
3:	subs	r0, #1
	bne	3b
	bx	lr

1:	.long	0x11110000, 0x00904ff0, 0x0151ffff, 0x00a0744f
	.long	0x205000e0

sc6531da_init_smc_asm_end:
	.global sc6531da_init_smc_asm_end

CODE32_FN sc6530_init_smc_asm
	push	{r4-r9,lr}
	adr	r6, 1f
	ldmia	r6!, {r0-r3}

	mov	r7, #0x20000000
	mov	r4, #0
	str	r0, [r7]
	str	r4, [r7, #0x04]
	str	r4, [r7, #0x20]
	str	r1, [r7, #0x24]
	str	r2, [r7, #0x28]
	str	r3, [r7, #0x2c]
	mov	r0, #100
	bl	3f

	ldmia	r6!, {r0-r3,r5}

	// psram
	ldr	r5, [r5]
	ands	r5, #1
	movne	r5, #0x30000000
	orr	r5, #0x04000000

	str	r0, [r7]
	str	r3, [r7, #0x04]
	eor	r8, r0, #0x100

	ldr	r0, [r7, #0x24]
	orr	r0, #0x20000
	str	r0, [r7, #0x24]
	strh	r4, [r5, r1]
	bl	2f
	strh	r4, [r5, r2]
	bl	2f
	ldr	r0, [r7, #0x24]
	bic	r0, #0x20000
	str	r0, [r7, #0x24]
	bl	2f

	ldmia	r6!, {r0-r2}
	str	r0, [r7, #0x24]
	str	r1, [r7, #0x28]
	str	r2, [r7, #0x2c]
	str	r8, [r7]
	str	r3, [r7, #0x04]
	mov	r0, #100
	bl	3f
	pop	{r4-r9,pc}

2:	mov	r0, #10
3:	subs	r0, #1
	bne	3b
	bx	lr

1:	.long	0x22220000, 0x00924ff0, 0x0151ffff, 0x00a0744f
	.long	0x222211e0, 0x10323e, 0x20, 0x8080, 0x205000e0
	.long	0x00ac1fff, 0x015115ff, 0x00501015

sc6530_init_smc_asm_end:
	.global sc6530_init_smc_asm_end

CODE32_FN get_cpsr
	mrs	r0, CPSR
	bx	lr

CODE32_FN set_cpsr_c
	msr	CPSR_c, r0
	bx	lr

DIV_CHECK = 1
DIV_UNROLL = 1
