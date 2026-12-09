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
// SC6531: 0.110 ms
CODE32_FN lcd_refresh_st7567_asm
	push	{r4-r10,lr}
	mov	r4, r0
	ldr	r10, lcd_refresh_st7567_data
	ldr	r9, lcd_refresh_st7567_data + 4
	add	r12, r10, #0x20000
	mov	lr, #0x20800000
	ldr	r8, =0x80808080
1:	ldr	r7, [lr]
	ands	r7, #2
	bne	1b
	str	r9, [r10]
2:	add	r5, r4, #128 * 64
	mov	r6, #0x3f
3:	ldr	r0, [r4], #128
	ldr	r1, [r5]
	ldr	r2, [r4], #128
	ldr	r3, [r5, #128]
	add	r0, r1
	add	r2, r3
	bic	r1, r0, r8
	bic	r3, r2, r8
	str	r1, [r5], #128
	and	r0, r8
	str	r3, [r5], #128
	and	r2, r8
	orr	r0, r2, r0, lsr #1
	orrs	r6, r0, r6, lsr #2
	bcs	3b
	mvn	r1, r6
4:	ldr	r0, [lr]
	tst	r0, #2
	bne	4b
	str	r1, [r12]
	sub	r4, #128 * 8 - 4
	adds	r7, #1 << 27
	bcc	2b
	add	r9, #1
	add	r4, #128 * 7
	tst	r9, #7
	bne	1b
	pop	{r4-r10,pc}

	.global lcd_refresh_st7567_data
lcd_refresh_st7567_data:
	.long	0, 0

CODE32_FN lcd_send_hx1230_asm
	mov	r12, #0x8a000000
	lsl	r1, #24
	ldr	r2, [r12, #0x20 << 3]!
	orr	r1, #1 << 23
	bic	r2, #0x700
1:	orr	r0, r2, r0, lsl #8
	str	r0, [r12]
	orr	r3, r0, #0x200
	lsr	r0, r1, #31
	lsls	r1, #1
	str	r3, [r12]
	bne	1b
	orr	r2, #0x700
	str	r2, [r12]
	bx	lr

CODE32_FN lcd_send_ssd1306_asm
	mov	r12, #0x8a000000
	ldr	r3, [r12, #0x40 << 3]
	lsls	r1, #25
	eor	r0, r3
	ands	r0, #1
	eor	r3, r0
	strne	r3, [r12, #0x40 << 3]
	ldr	r2, [r12, #0x10 << 3]!
	orr	r1, #1 << 24
1:	bic	r2, #0x1c00
	orrcs	r2, #0x400
	str	r2, [r12]
	orr	r2, #0x800
	lsls	r1, #1
	str	r2, [r12]
	bne	1b
	orr	r2, #0x1c00
	str	r2, [r12]
	bx	lr

// SC6530C: 3.925 ms
CODE32_FN lcd_refresh_hx1230_asm
	push	{r4-r10,lr}
	add	r4, r0, #96
	mov	r12, #0x8a000000
	ldr	r8, =0x80808080
	mov	r7, #9
1:	rsb	r1, r7, #0xb9
	and	r10, r1, #8
	lsl	r1, #24
	orr	r1, #0x10 << 16
	mov	r0, #8
	bl	4f
	lsr	r10, #1
	sub	r7, #96 << 16
2:	sub	r4, #4
	mov	r9, r4
	add	r5, r4, #96 * 68
	mov	r6, #0x3f
	lsr	r6, r10
3:	ldr	r0, [r9], #96
	ldr	r1, [r5]
	ldr	r2, [r9], #96
	ldr	r3, [r5, #96]
	add	r0, r1
	add	r2, r3
	bic	r1, r0, r8
	bic	r3, r2, r8
	str	r1, [r5], #96
	and	r0, r8
	str	r3, [r5], #96
	and	r2, r8
	orr	r0, r2, r0, lsr #1
	orrs	r6, r0, r6, lsr #2
	bcs	3b
	mvn	r1, r6, lsr r10
	mov	r0, #0x1f
	bl	4f
	adds	r7, #4 << 16
	bmi	2b
	add	r4, #96 * 9
	subs	r7, #1
	bhi	1b
	pop	{r4-r10,pc}

4:	ldr	r2, [r12, #0x20 << 3]
	lsrs	r0, #1
2:	and	r3, r1, #0xff << 24
	lsl	r1, #8
	orr	r3, #1 << 23
1:	bic	r2, #0x700
	orrcs	r2, #0x100
	str	r2, [r12, #0x20 << 3]
	orr	r2, #0x200
	lsls	r3, #1
	str	r2, [r12, #0x20 << 3]
	bne	1b
	lsrs	r0, #1
	bne	2b
	orr	r2, #0x700
	str	r2, [r12, #0x20 << 3]
	bx	lr

// SC6531E: 1.508 ms
CODE32_FN lcd_refresh_ssd1306_asm
	push	{r4-r8,lr}
	mov	r4, r0
	mov	r12, #0x8a000000
	ldr	r8, =0x80808080
	mov	r7, #6
.if 0 // page addressing mode
1:	ldr	r6, [r12, #0x40 << 3]
	bic	r6, #1
	str	r6, [r12, #0x40 << 3]
	rsb	r1, r7, #0xb6
	lsls	r1, #25
	orr	r1, #(0x12 * 2 + 1) << 8
	bl	4f
	orr	r6, #1
	str	r6, [r12, #0x40 << 3]
.else // horizontal addressing mode
	ldr	r0, [r12, #0x40 << 3]
	orr	r0, #1
	str	r0, [r12, #0x40 << 3]
1:
.endif
2:	add	r5, r4, #64 * 48
	mov	r6, #0x3f
3:	ldr	r0, [r4], #64
	ldr	r1, [r5]
	ldr	r2, [r4], #64
	ldr	r3, [r5, #64]
	add	r0, r1
	add	r2, r3
	bic	r1, r0, r8
	bic	r3, r2, r8
	str	r1, [r5], #64
	and	r0, r8
	str	r3, [r5], #64
	and	r2, r8
	orr	r0, r2, r0, lsr #1
	orrs	r6, r0, r6, lsr #2
	bcs	3b

	// r1 = bswap32(r6)
	mov	lr, #0xff0000
	orr	lr, #0xff
	and	r1, lr, r6, ror #24
	and	r6, lr
	orr	r1, r1, r6, ror #8

	lsls	r1, #1
	orr	r1, #1
	bl	4f
	sub	r4, #64 * 8 - 4
	adds	r7, #1 << 28
	bcc	2b
	add	r4, #64 * 7
	subs	r7, #1
	bhi	1b
	pop	{r4-r8,pc}

4:	ldr	r2, [r12, #0x10 << 3]
1:	bic	r2, #0x1c00
	orrcs	r2, #0x400
	str	r2, [r12, #0x10 << 3]
	orr	r2, #0x800
	lsls	r1, #1
	str	r2, [r12, #0x10 << 3]
	bne	1b
	orr	r2, #0x1c00
	str	r2, [r12, #0x10 << 3]
	bx	lr

