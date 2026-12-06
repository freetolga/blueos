.arch armv5te
	.syntax unified
	.code 32

	.extern pxCurrentTCB
	.extern ulCriticalNesting
	.extern vTaskSwitchContext
	.extern vPortIRQDispatch

	.global vPortStartFirstTask
	.global vPortYieldProcessor
	.global vPortIRQHandler

.macro portSAVE_CONTEXT
	stmdb	sp!, {r0}
	stmdb	sp, {sp}^
	nop
	sub	sp, sp, #4
	ldmia	sp!, {r0}

	stmdb	r0!, {lr}
	mov	lr, r0
	ldmia	sp!, {r0}

	stmdb	lr, {r0-lr}^
	nop
	sub	lr, lr, #60

	mrs	r0, spsr
	stmdb	lr!, {r0}

	ldr	r0, =ulCriticalNesting
	ldr	r0, [r0]
	stmdb	lr!, {r0}

	ldr	r0, =pxCurrentTCB
	ldr	r0, [r0]
	str	lr, [r0]
.endm

.macro portRESTORE_CONTEXT
	ldr	r0, =pxCurrentTCB
	ldr	r0, [r0]
	ldr	lr, [r0]

	ldr	r0, =ulCriticalNesting
	ldmfd	lr!, {r1}
	str	r1, [r0]

	ldmfd	lr!, {r0}
	msr	spsr_cxsf, r0

	ldmfd	lr, {r0-r14}^
	nop
	ldr	lr, [lr, #+60]
	subs	pc, lr, #4
.endm


.section .text.vPortStartFirstTask, "ax", %progbits
	.p2align 2
	.type vPortStartFirstTask, %function
vPortStartFirstTask:
	msr	cpsr_c, #0xd3		/* SVC modu, IRQ/FIQ kapali */
	portRESTORE_CONTEXT

	.section .text.vPortYieldProcessor, "ax", %progbits
	.p2align 2
	.type vPortYieldProcessor, %function
vPortYieldProcessor:
	add	lr, lr, #4
	portSAVE_CONTEXT
	ldr	r0, =vTaskSwitchContext
	blx	r0
	portRESTORE_CONTEXT

	.section .text.vPortIRQHandler, "ax", %progbits
	.p2align 2
	.type vPortIRQHandler, %function
vPortIRQHandler:
	portSAVE_CONTEXT
	ldr	r0, =vPortIRQDispatch
	blx	r0
	portRESTORE_CONTEXT
