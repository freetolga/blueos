#ifndef PORTMACRO_H
#define PORTMACRO_H

#include <stdint.h>

#define portCHAR        char
#define portFLOAT       float
#define portDOUBLE      double
#define portLONG        long
#define portSHORT       short
#define portSTACK_TYPE  uint32_t
#define portBASE_TYPE   long

typedef portSTACK_TYPE StackType_t;
typedef long BaseType_t;
typedef unsigned long UBaseType_t;

#if ( configUSE_16_BIT_TICKS == 1 )
    typedef uint16_t TickType_t;
    #define portMAX_DELAY ( TickType_t ) 0xffff
#else
    typedef uint32_t TickType_t;
    #define portMAX_DELAY ( TickType_t ) 0xffffffffUL
#endif

#define portSTACK_GROWTH            ( -1 )
#define portTICK_PERIOD_MS          ( ( TickType_t ) 1000 / configTICK_RATE_HZ )
#define portBYTE_ALIGNMENT          8
#define portNOP()                   __asm__ __volatile__( "nop" )

/* asmcode.s icindeki ARM32 CPSR yardimcilari */
extern uint32_t get_cpsr(void);
extern void set_cpsr_c(uint32_t cpsr);

#define portDISABLE_INTERRUPTS()    set_cpsr_c(get_cpsr() | 0x80u)
#define portENABLE_INTERRUPTS()     set_cpsr_c(get_cpsr() & ~0x80u)

extern void vPortEnterCritical(void);
extern void vPortExitCritical(void);

#define portENTER_CRITICAL()        vPortEnterCritical()
#define portEXIT_CRITICAL()         vPortExitCritical()

#define portYIELD()                 __asm__ __volatile__( "swi 0" ::: "memory" )
#define portYIELD_FROM_ISR(x)       do { if (x) vTaskSwitchContext(); } while (0)

#define portTASK_FUNCTION_PROTO( vFunction, pvParameters ) void vFunction( void *pvParameters )
#define portTASK_FUNCTION( vFunction, pvParameters )       void vFunction( void *pvParameters )

#endif /* PORTMACRO_H */
