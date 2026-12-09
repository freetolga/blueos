#ifndef JS_NATIVE_API_H
#define JS_NATIVE_API_H

#include <stdint.h>

/* Ortak tus kodlari (hem B310E hem SDL3 simulatoru ayni kodlari doner) */
enum {
    BLUE_KEY_NONE  = 0,
    BLUE_KEY_UP    = 1,
    BLUE_KEY_DOWN  = 2,
    BLUE_KEY_LEFT  = 3,
    BLUE_KEY_RIGHT = 4,
    BLUE_KEY_OK    = 5,
    BLUE_KEY_BACK  = 6
};

/* JerryScript'e tum ortak fonksiyon ve sabitleri kaydeder */
void js_native_api_register(void);

#ifndef BLUEOS_SIM
#include <stdbool.h>
void js_native_set_app_active(bool active);
bool js_native_is_app_active(void);
void js_native_push_key(int hw_key);
#endif

#endif /* JS_NATIVE_API_H */
