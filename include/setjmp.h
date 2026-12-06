#ifndef _SETJMP_H
#define _SETJMP_H

#include <stdint.h>

/* r4-r11 (8) + sp + lr = 10 word */
typedef uint32_t jmp_buf[10];

/* returns_twice kritik: -O2 optimizasyonunda derleyicinin register'lari bozmasini engeller */
int  setjmp(jmp_buf env) __attribute__((returns_twice));
void longjmp(jmp_buf env, int val) __attribute__((noreturn));

#endif
