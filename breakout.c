#include "breakout.h"
#include "plot.h"
#include "syscode.h"
#include "jerryscript.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

extern volatile uint16_t *framebuf;
extern volatile SemaphoreHandle_t lcd_mutex;
extern volatile SemaphoreHandle_t keypad_mutex;

typedef struct {
    uint8_t *fb;
    unsigned w;
    unsigned h;
    unsigned cx;
    unsigned cy;
    uint16_t fg;
    uint16_t bg;
} lcd_con_t;


#define X(num, name) KEYPAD_##name = num,
enum { KEYPAD_ENUM(X) };
#undef X

#define BRK_COLS 8
#define BRK_ROWS 4

static inline void brk_lock(void) {
    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreTake(lcd_mutex, portMAX_DELAY);
}

static inline void brk_unlock(void) {
    if (lcd_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreGive(lcd_mutex);
}

static void brk_rect(int x, int y, int w, int h, uint16_t color) {
    extern volatile lcd_con_t con;
    if (!con.fb || w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > (int)con.w ? (int)con.w : x + w;
    int y1 = y + h > (int)con.h ? (int)con.h : y + h;
    uint8_t lo = (uint8_t)(color & 0xFFu);
    uint8_t hi = (uint8_t)(color >> 8);
    for (int py = y0; py < y1; py++) {
        size_t off = ((size_t)py * con.w + (size_t)x0) * 2u;
        for (int px = x0; px < x1; px++) {
            con.fb[off++] = lo;
            con.fb[off++] = hi;
        }
    }
}

void breakout_run(void) {
    extern volatile lcd_con_t con;
    if (!con.fb || con.w < 60 || con.h < 80) return;

    const int W = (int)con.w;
    const int H = (int)con.h;

    const int paddle_w = W / 5 > 24 ? W / 5 : 24;
    const int paddle_h = 5;
    const int paddle_y = H - 14;
    const int ball_sz  = 4;

    const int margin_x = 4;
    const int gap = 2;
    const int top_y = 10;
    const int brick_w = (W - margin_x * 2 - gap * (BRK_COLS - 1)) / BRK_COLS;
    const int brick_h = 6;

    static const uint16_t row_colors[BRK_ROWS] = {
        0xF800u, /* kirmizi */
        0xFD20u, /* turuncu */
        0xFFE0u, /* sari */
        0x07E0u  /* yesil */
    };

    bool bricks[BRK_ROWS][BRK_COLS];
    int remaining = BRK_ROWS * BRK_COLS;
    for (int r = 0; r < BRK_ROWS; r++) {
        for (int c = 0; c < BRK_COLS; c++) {
            bricks[r][c] = true;
        }
    }

    int px = (W - paddle_w) / 2;
    int bx = W / 2 - ball_sz / 2;
    int by = paddle_y - ball_sz - 2;
    int vx = 2;
    int vy = -2;

    for (;;) {
        int ev_key = 0;
        int ev_type = sys_event(&ev_key);
        if (ev_type == EVENT_KEYDOWN) {
            if (ev_key == KEYPAD_LEFT || ev_key == KEYPAD_4) {
                px -= paddle_w / 2;
            } else if (ev_key == KEYPAD_RIGHT || ev_key == KEYPAD_6) {
                px += paddle_w / 2;
            } else if (ev_key == KEYPAD_RSOFT || ev_key == KEYPAD_LSOFT) {
                break;
            }
            if (px < margin_x) px = margin_x;
            if (px + paddle_w > W - margin_x) px = W - margin_x - paddle_w;
        }

        bx += vx;
        by += vy;

        /* Sol / sag / ust duvar */
        if (bx <= margin_x) {
            bx = margin_x;
            vx = -vx;
        } else if (bx + ball_sz >= W - margin_x) {
            bx = W - margin_x - ball_sz;
            vx = -vx;
        }
        if (by <= 4) {
            by = 4;
            vy = -vy;
        }

        /* Alt sinir (can kaybi -> cikis) */
        if (by + ball_sz >= H) {
            break;
        }

        /* Raket carpismasi */
        if (vy > 0 &&
            by + ball_sz >= paddle_y && by <= paddle_y + paddle_h &&
            bx + ball_sz >= px && bx <= px + paddle_w) {
            by = paddle_y - ball_sz;
            vy = -vy;
            int hit = (bx + ball_sz / 2) - (px + paddle_w / 2);
            if (hit < -paddle_w / 4 && vx > -3) vx--;
            else if (hit > paddle_w / 4 && vx < 3) vx++;
        }

        /* Tugla carpismasi */
        for (int r = 0; r < BRK_ROWS; r++) {
            for (int c = 0; c < BRK_COLS; c++) {
                if (!bricks[r][c]) continue;
                int rx = margin_x + c * (brick_w + gap);
                int ry = top_y + r * (brick_h + gap);
                if (bx + ball_sz >= rx && bx <= rx + brick_w &&
                    by + ball_sz >= ry && by <= ry + brick_h) {
                    bricks[r][c] = false;
                    remaining--;
                    vy = -vy;
                    goto bricks_done;
                }
            }
        }
bricks_done:
        if (remaining <= 0) {
            break;
        }

        /* Cizim */
        brk_lock();
        brk_rect(0, 0, W, H, 0x0000u);
        for (int r = 0; r < BRK_ROWS; r++) {
            for (int c = 0; c < BRK_COLS; c++) {
                if (bricks[r][c]) {
                    int rx = margin_x + c * (brick_w + gap);
                    int ry = top_y + r * (brick_h + gap);
                    brk_rect(rx, ry, brick_w, brick_h, row_colors[r]);
                }
            }
        }
        brk_rect(px, paddle_y, paddle_w, paddle_h, 0xFFFFu);
        brk_rect(bx, by, ball_sz, ball_sz, 0x07FFu);
        brk_unlock();

        vTaskDelay(pdMS_TO_TICKS(25));
    }

    brk_lock();
    brk_rect(0, 0, W, H, 0x0000u);
    con.cx = 0;
    con.cy = 0;
    brk_unlock();
}

static jerry_value_t js_game_handler(const jerry_call_info_t *call_info_p,
                                     const jerry_value_t args_p[],
                                     const jerry_length_t args_cnt) {
    (void)call_info_p;
    (void)args_p;
    (void)args_cnt;
    if (keypad_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreTake(keypad_mutex, portMAX_DELAY);
    breakout_run();
    if (keypad_mutex != NULL && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
        xSemaphoreTake(keypad_mutex, portMAX_DELAY);

    return jerry_undefined();
}

void breakout_register_js(void) {
    jerry_value_t global = jerry_current_realm();
    jerry_value_t prop = jerry_string_sz("game");
    jerry_value_t func = jerry_function_external(js_game_handler);
    jerry_value_t res  = jerry_object_set(global, prop, func);
    jerry_value_free(res);
    jerry_value_free(func);
    jerry_value_free(prop);
    jerry_value_free(global);
}
