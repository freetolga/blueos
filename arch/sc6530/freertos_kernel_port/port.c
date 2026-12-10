#include "FreeRTOS.h"
#include "task.h"
#include "common.h"

#define portINITIAL_SPSR            ( ( StackType_t ) 0x1F ) /* SYS mode, IRQ/FIQ acik */
#define portTHUMB_MODE_BIT          ( ( StackType_t ) 0x20 )
#define portNO_CRITICAL_NESTING     ( ( uint32_t ) 0 )

/* SC6530 (CHIP=3) Timer 2 (26 MHz, INTC IRQ bit 23) */
#define SC6530_TICK_TIMER_ADDR      0x81000040u
#define SC6530_TICK_TIMER_FREQ_HZ   26000000u
#define SC6530_TICK_IRQ_BIT         23u

volatile uint32_t ulCriticalNesting = 9999UL;

extern void vPortStartFirstTask(void);
extern void set_mode_sp(int mode, uint32_t sp);

/* SVC (SWI) modu icin ayri stack (syscode.c IRQ ve SVC'yi ayni sp'ye veriyor) */
static uint32_t svc_stack[64] __attribute__((aligned(8)));

typedef void (*irq_fn_t)(void);
#define SYSCODE_IRQ_HANDLER_PTR     ( *(volatile irq_fn_t *)0xFFFF0020u )

static void prvSetupTimerInterrupt(void) {
    const uint32_t timer = SC6530_TICK_TIMER_ADDR;
    const uint32_t load  = SC6530_TICK_TIMER_FREQ_HZ / (uint32_t)configTICK_RATE_HZ;

    /* APB Timer 0..2 enable + reset (SC6530: 0x8b0000a0 / 0x8b000060) */
    MEM4(0x8b0000a0u) = 0x410000u;
    MEM4(0x8b000060u) = 0x2000u;
    DELAY(1000)
    MEM4(0x8b000064u) = 0x2000u;
    DELAY(1000)

    /* Timer 2 yapilandirmasi */
    MEM4(timer + 0x08u) = 0u;    /* durdur */
    MEM4(timer + 0x00u) = load;  /* 100 Hz icin 260000 */
    MEM4(timer + 0x0cu) = 1u;    /* timer IRQ enable */

    /* INT_IRQ_ENABLE: SC6530 Timer 2 = bit 23 (mevcut KPD/LCDC bitlerini ezme) */
    MEM4(0x80000008u) |= (1u << SC6530_TICK_IRQ_BIT);

    /* Periyodik (auto-reload) modda baslat */
    MEM4(timer + 0x08u) = 0xc0u;
}

static int prvIsTickInterruptPending(void) {
    const uint32_t timer = SC6530_TICK_TIMER_ADDR;
    if (MEM4(timer + 0x0cu) & 4u) {
        MEM4(timer + 0x0cu) = 9u; /* IRQ flag temizle + enable koru */
        return 1;
    }
    return 0;
}

StackType_t *pxPortInitialiseStack(StackType_t *pxTopOfStack,
                                   TaskFunction_t pxCode,
                                   void *pvParameters) {
    StackType_t *pxOriginalTOS = pxTopOfStack;

    *pxTopOfStack = (StackType_t)pxCode + 4u; /* subs pc, lr, #4 dengelemesi */
    pxTopOfStack--;

    *pxTopOfStack = (StackType_t)0xAAAAAAAAu; /* R14 (LR) */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)pxOriginalTOS; /* R13 (SP) */
    pxTopOfStack--;

    *pxTopOfStack = (StackType_t)0x12121212u; /* R12 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x11111111u; /* R11 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x10101010u; /* R10 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x09090909u; /* R9 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x08080808u; /* R8 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x07070707u; /* R7 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x06060606u; /* R6 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x05050505u; /* R5 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x04040404u; /* R4 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x03030303u; /* R3 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x02020202u; /* R2 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)0x01010101u; /* R1 */
    pxTopOfStack--;
    *pxTopOfStack = (StackType_t)pvParameters; /* R0 */
    pxTopOfStack--;

    *pxTopOfStack = portINITIAL_SPSR;
    if (((uintptr_t)pxCode & 1u) != 0u) {
        *pxTopOfStack |= portTHUMB_MODE_BIT;
    }
    pxTopOfStack--;

    *pxTopOfStack = portNO_CRITICAL_NESTING;

    return pxTopOfStack;
}

BaseType_t xPortStartScheduler(void) {
    set_mode_sp(0xD3u, (uint32_t)(uintptr_t)&svc_stack[64]);
    prvSetupTimerInterrupt();
    vPortStartFirstTask();
    return 0;
}

void vPortEndScheduler(void) {
    for (;;) {}
}

void vPortEnterCritical(void) {
    portDISABLE_INTERRUPTS();
    ulCriticalNesting++;
}

void vPortExitCritical(void) {
    if (ulCriticalNesting > portNO_CRITICAL_NESTING) {
        ulCriticalNesting--;
        if (ulCriticalNesting == portNO_CRITICAL_NESTING) {
            portENABLE_INTERRUPTS();
        }
    }
}

extern BaseType_t sc6530_periph_irq_handler(void);

void vPortIRQDispatch(void) {
    BaseType_t need_switch = pdFALSE;

    if (prvIsTickInterruptPending()) {
        if (xTaskIncrementTick() != pdFALSE) {
            need_switch = pdTRUE;
        }
    }

    if (sc6530_periph_irq_handler() != pdFALSE) {
        need_switch = pdTRUE;
    }

    if (need_switch != pdFALSE) {
        vTaskSwitchContext();
    }
}
