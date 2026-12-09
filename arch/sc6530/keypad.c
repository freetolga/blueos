#include "FreeRTOS.h"
#include <stdint.h>
#include <stdbool.h>
#include "keypad.h"
#include "semphr.h"
#include "lcd.h"
#include "kernel.h"
#define DEL 0x7F
#define MOD_SHIFT (1u << 0) /* # tusu: buyuk harf */
#define MOD_SYM   (1u << 1) /* * tusu: JS sembolleri */

int cx_old;
int cy_old;

// the abc mode of all number keys
char key_1_abc[] = {',', '.', '?', '!', '\'', '\"', '-', '@', ';', '/', '_', '1'};
char key_2_abc[] = {'a', 'b', 'c', '2'};
char key_3_abc[] = {'d', 'e', 'f', '3'};
char key_4_abc[] = {'g', 'h', 'i', '4'};
char key_5_abc[] = {'j', 'k', 'l', '5'};
char key_6_abc[] = {'m', 'n', 'o', '6'};
char key_7_abc[] = {'p', 'q', 'r', 's', '7'};
char key_8_abc[] = {'t', 'u', 'v', '8'};
char key_9_abc[] = {'w', 'x', 'y', 'z', '9'};

// the JS symbol mode of all number keys
static const char key_1_sym[] = {'(', ')', '{', '}'};
static const char key_2_sym[] = {'[', ']', '<', '>'};
static const char key_3_sym[] = {'=', '+', '-', '*'};
static const char key_4_sym[] = {'/', '%', '!', '?'};
static const char key_5_sym[] = {'&', '|', '^', '~'};
static const char key_6_sym[] = {';', ':', ',', '.'};
static const char key_7_sym[] = {'"', '\'', '`', '\\'};
static const char key_8_sym[] = {'_', '$', '@', '#'};
static const char key_9_sym[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};



static char last_cmd[256];
static uint8_t last_cmd_len = 0;
volatile SemaphoreHandle_t keypad_mutex;

void input_submit(char c) {
    input_box[input_write_pos] = c;
    lcd_putc(c);
    input_write_pos++;
}


void vTaskKeypad(void *pvParameters) {
    (void)pvParameters;
    int key, prev_key = 0, repeats = 0, wait_ticks = 0;
    uint8_t modmask = 0;
    uint8_t line_start = input_write_pos;
    char c = 0;

    for (;;) {
        int type = sys_event(&key);
        if (type == EVENT_KEYDOWN) {
            if (js_native_is_app_active()) {
                js_native_push_key(key);
                continue;
            }
            if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
            if (input_write_mutex != NULL) xSemaphoreTake(input_write_mutex, portMAX_DELAY);

            wait_ticks = 0;

            /* UP: mevcut satiri temizle ve son komutu geri yaz */
            if (key == KEYPAD_UP) {
                if (c != 0) {
                    fill_rect_rgb565(con.cx, con.cy, FONT_ADVANCE_X, FONT_GLYPH_H, con.bg);
                    c = 0;
                    repeats = 0;
                }
                while (input_write_pos != line_start) {
                    input_write_pos--;
                    input_box[input_write_pos] = '\0';
                    lcd_backspace();
                }
                for (uint8_t i = 0; i < last_cmd_len; i++) {
                    input_submit(last_cmd[i]);
                }
                prev_key = 0;
                if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                continue;
            } 
            /* LEFT / RIGHT: mevcut satir icinde imlec navigasyonu */
            if (key == KEYPAD_LEFT || key == KEYPAD_RIGHT) {
                if (c != 0) {
                    fill_rect_rgb565(con.cx, con.cy, FONT_ADVANCE_X, FONT_GLYPH_H, con.bg);
                    c = 0;
                    repeats = 0;
                }
                if (key == KEYPAD_LEFT && input_write_pos > line_start) {
                    input_write_pos--;
                    if (con.cx >= FONT_ADVANCE_X) {
                        con.cx -= FONT_ADVANCE_X;
                    } else if (con.cy >= FONT_GLYPH_H) {
                        con.cy -= FONT_GLYPH_H;
                        con.cx = (con.w / FONT_ADVANCE_X - 1) * FONT_ADVANCE_X;
                    }
                } else if (key == KEYPAD_RIGHT && input_box[input_write_pos] != '\0') {
                    lcd_putc(input_box[input_write_pos]);
                    input_write_pos++;
                }
                prev_key = 0;
                if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                continue;
            }
            /* RSOFT: once bekleyen onizlemeyi iptal et, yoksa son harfi sil */
            if (key == KEYPAD_RSOFT) {
                if (c != 0) {
                    fill_rect_rgb565(con.cx, con.cy, FONT_ADVANCE_X, FONT_GLYPH_H, con.bg);
                    c = 0;
                    repeats = 0;
                    prev_key = 0;
                } else if (input_write_pos != input_read_pos) {
                    input_write_pos--;
                    input_box[input_write_pos] = '\0';
                    lcd_backspace();
                }
                if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                continue;
            }

            /* * : JS sembol modu, # : buyuk harf modu */
            if (key == KEYPAD_STAR || key == KEYPAD_HASH) {
                if (c != 0) {
                    input_submit(c);
                    c = 0;
                    repeats = 0;
                }
                if (key == KEYPAD_STAR) modmask ^= MOD_SYM;
                if (key == KEYPAD_HASH) modmask ^= MOD_SHIFT;
                prev_key = 0;
                if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                continue;
            }

            /* Farkli bir tusa basildiysa bekleyen karakteri onayla */
            if (c != 0 && key != prev_key) {
                input_submit(c);
                c = 0;
                repeats = 0;
            }

#define PICK_KEY(abc, sym) \
    ((modmask & MOD_SYM) \
        ? key_wraparound(sym, &repeats, sizeof(sym)) \
        : key_wraparound(abc, &repeats, sizeof(abc)))

            switch (key) {
                case KEYPAD_1: c = PICK_KEY(key_1_abc, key_1_sym); break;
                case KEYPAD_2: c = PICK_KEY(key_2_abc, key_2_sym); break;
                case KEYPAD_3: c = PICK_KEY(key_3_abc, key_3_sym); break;
                case KEYPAD_4: c = PICK_KEY(key_4_abc, key_4_sym); break;
                case KEYPAD_5: c = PICK_KEY(key_5_abc, key_5_sym); break;
                case KEYPAD_6: c = PICK_KEY(key_6_abc, key_6_sym); break;
                case KEYPAD_7: c = PICK_KEY(key_7_abc, key_7_sym); break;
                case KEYPAD_8: c = PICK_KEY(key_8_abc, key_8_sym); break;
                case KEYPAD_9: c = PICK_KEY(key_9_abc, key_9_sym); break;
                case KEYPAD_0:
                    input_submit(' ');
                    c = 0;
                    repeats = 0;
                    break;
                case KEYPAD_CENTER: {
                    while (input_box[input_write_pos] != '\0') {
                        input_write_pos++;
                    }
                    uint8_t len = (uint8_t)(input_write_pos - line_start);
                    if (len > 0) {
                        for (uint8_t i = 0; i < len; i++) {
                            last_cmd[i] = input_box[(uint8_t)(line_start + i)];
                        }
                        last_cmd_len = len;
                    }
                    input_submit('\n');
                    line_start = input_write_pos;
                    input_ready = true;
                    c = 0;
                    repeats = 0;
                    break;
                }
                default:
                    break;
            }
#undef PICK_KEY

            if (!(modmask & MOD_SYM) && (modmask & MOD_SHIFT) && c >= 'a' && c <= 'z') {
                c = (char)(c - ('a' - 'A'));
            }

            prev_key = key;
            if (c != 0) {
                lcd_key_preview(c);
            }

            if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
            if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
        } else {
            vTaskDelay(pdMS_TO_TICKS(20));
            if (c != 0) {
                wait_ticks++;
                if (wait_ticks >= 50) { /* ~1 saniye sonra otomatik onayla */
                    if (lcd_mutex != NULL) xSemaphoreTake(lcd_mutex, portMAX_DELAY);
                    if (input_write_mutex != NULL) xSemaphoreTake(input_write_mutex, portMAX_DELAY);
                    input_submit(c);
                    c = 0;
                    repeats = 0;
                    wait_ticks = 0;
                    if (input_write_mutex != NULL) xSemaphoreGive(input_write_mutex);
                    if (lcd_mutex != NULL) xSemaphoreGive(lcd_mutex);
                }
            }
        }
    }
}
