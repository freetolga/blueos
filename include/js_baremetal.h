 /* ---------- Donanim / Simulator HAL ---------- */
#include "arch.h"
#include "lcd.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"

extern volatile lcd_con_t con;
extern volatile SemaphoreHandle_t lcd_mutex;

static inline void hal_lock(void) {
    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreTake(lcd_mutex, portMAX_DELAY);
}

static inline void hal_unlock(void) {
    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreGive(lcd_mutex);
}

static int hal_scr_w(void) { return (int)con.w; }
static int hal_scr_h(void) { return (int)con.h; }

static void hal_rect(int x, int y, int w, int h, uint16_t color) {
    if (!con.fb || w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > (int)con.w ? (int)con.w : x + w;
    int y1 = y + h > (int)con.h ? (int)con.h : y + h;
    uint8_t lo = (uint8_t)(color & 0xFFu);
    uint8_t hi = (uint8_t)(color >> 8);

    hal_lock();
    for (int py = y0; py < y1; py++) {
        size_t off = ((size_t)py * con.w + (size_t)x0) * 2u;
        for (int px = x0; px < x1; px++) {
            con.fb[off++] = lo;
            con.fb[off++] = hi;
        }
    }
    hal_unlock();
}

static void hal_cls(uint16_t color) {
    hal_rect(0, 0, (int)con.w, (int)con.h, color);
}

static void hal_flip(void) {
    /* B310E dogrudan framebuffer'a cizer; gerekirse LCD flush buraya eklenir */
    lcd_mark_dirty();
}

#include "queue.h"

static QueueHandle_t g_key_queue = NULL;
static volatile bool g_app_active = false;

static int map_hw_key(int k) {
    switch (k) {
        case KEYPAD_UP:
        case KEYPAD_2:     return BLUE_KEY_UP;
        case KEYPAD_DOWN:
        case KEYPAD_8:     return BLUE_KEY_DOWN;
        case KEYPAD_LEFT:
        case KEYPAD_4:     return BLUE_KEY_LEFT;
        case KEYPAD_RIGHT:
        case KEYPAD_6:     return BLUE_KEY_RIGHT;
        case KEYPAD_CENTER:
        case KEYPAD_5:     return BLUE_KEY_OK;
        case KEYPAD_RSOFT:
        case KEYPAD_LSOFT: return BLUE_KEY_BACK;
        default:           return BLUE_KEY_NONE;
    }
}

void js_native_set_app_active(bool active) {
    if (g_key_queue == NULL) {
        g_key_queue = xQueueCreate(16, sizeof(int));
    }
    if (active && g_key_queue != NULL) {
        xQueueReset(g_key_queue);
    }
    g_app_active = active;
}

bool js_native_is_app_active(void) {
    return g_app_active;
}

void js_native_push_key(int hw_key) {
    if (!g_app_active || g_key_queue == NULL) return;
    int mapped = map_hw_key(hw_key);
    if (mapped != BLUE_KEY_NONE) {
        xQueueSend(g_key_queue, &mapped, 0);
    }
}

static int hal_key(void) {
    if (g_key_queue == NULL) return BLUE_KEY_NONE;
    int k = BLUE_KEY_NONE;
    if (xQueueReceive(g_key_queue, &k, 0) == pdTRUE) {
        return k;
    }
    return BLUE_KEY_NONE;
}

static void hal_sleep(uint32_t ms) {
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static uint32_t hal_ticks(void) {
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}
