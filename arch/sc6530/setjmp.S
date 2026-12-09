.arch armv5te
	.syntax unified
	.arm
	.text
	.align 2

	.global setjmp
	.type setjmp, %function
setjmp:
	stmia	r0!, {r4-r11}
	str	sp, [r0], #4
	str	lr, [r0], #4
	mov	r0, #0
	bx	lr

	.global longjmp
	.type longjmp, %function
longjmp:
	ldmia	r0!, {r4-r11}
	ldr	sp, [r0], #4
	ldr	lr, [r0], #4
	movs	r0, r1
	moveq	r0, #1          /* C standardi: val == 0 ise 1 don */
	bx	lr
