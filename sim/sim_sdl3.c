#include <SDL3/SDL.h>
#include "jerryscript.h"
#include "js_native_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#define SIM_W     128
#define SIM_H     160
#define SIM_SCALE 4

static SDL_Window   *g_win = NULL;
static SDL_Renderer *g_ren = NULL;
static SDL_Texture  *g_tex = NULL;
static uint16_t      g_fb[SIM_W * SIM_H];
static bool          g_quit = false;

/* ---------- js_native_api.c icin HAL fonksiyonlari ---------- */

int hal_scr_w(void) { return SIM_W; }
int hal_scr_h(void) { return SIM_H; }

void hal_rect(int x, int y, int w, int h, uint16_t color) {
    if (w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = (x + w > SIM_W) ? SIM_W : (x + w);
    int y1 = (y + h > SIM_H) ? SIM_H : (y + h);

    for (int py = y0; py < y1; py++) {
        uint16_t *row = &g_fb[py * SIM_W];
        for (int px = x0; px < x1; px++) {
            row[px] = color;
        }
    }
}

void hal_cls(uint16_t color) {
    hal_rect(0, 0, SIM_W, SIM_H, color);
}

void hal_flip(void) {
    SDL_UpdateTexture(g_tex, NULL, g_fb, SIM_W * (int)sizeof(uint16_t));
    SDL_RenderClear(g_ren);
    SDL_RenderTexture(g_ren, g_tex, NULL, NULL);
    SDL_RenderPresent(g_ren);
}

int hal_key(void) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_QUIT) {
            g_quit = true;
            return BLUE_KEY_BACK;
        }
        if (ev.type == SDL_EVENT_KEY_DOWN) {
            switch (ev.key.key) {
                case SDLK_UP:
                case SDLK_W:         return BLUE_KEY_UP;
                case SDLK_DOWN:
                case SDLK_S:         return BLUE_KEY_DOWN;
                case SDLK_LEFT:
                case SDLK_A:         return BLUE_KEY_LEFT;
                case SDLK_RIGHT:
                case SDLK_D:         return BLUE_KEY_RIGHT;
                case SDLK_RETURN:
                case SDLK_SPACE:     return BLUE_KEY_OK;
                case SDLK_ESCAPE:
                case SDLK_BACKSPACE: return BLUE_KEY_BACK;
                default: break;
            }
        }
    }
    return g_quit ? BLUE_KEY_BACK : BLUE_KEY_NONE;
}

void hal_sleep(uint32_t ms) {
    SDL_Delay(ms);
}

uint32_t hal_ticks(void) {
    return (uint32_t)SDL_GetTicks();
}

/* ---------- Dosya okuma ve calistirma ---------- */

static char *read_file_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);

    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(f); return NULL; }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';
    *out_len = rd;
    return buf;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Kullanim: %s <script.js>\n", argv[0]);
        return 1;
    }

    size_t code_len = 0;
    char *code = read_file_all(argv[1], &code_len);
    if (!code) {
        fprintf(stderr, "Dosya acilamadi: %s\n", argv[1]);
        return 1;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "SDL_Init hatasi: %s\n", SDL_GetError());
        free(code);
        return 1;
    }

    g_win = SDL_CreateWindow("BlueOS Simulator", SIM_W * SIM_SCALE, SIM_H * SIM_SCALE, 0);
    g_ren = SDL_CreateRenderer(g_win, NULL);
    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_RGB565,
                              SDL_TEXTUREACCESS_STREAMING, SIM_W, SIM_H);
    SDL_SetTextureScaleMode(g_tex, SDL_SCALEMODE_NEAREST);

    hal_cls(0);
    hal_flip();

    jerry_init(JERRY_INIT_EMPTY);
    js_native_api_register();

    jerry_value_t parsed = jerry_parse((const jerry_char_t *)code, code_len, NULL);
    if (jerry_value_is_exception(parsed)) {
        fprintf(stderr, "JS syntax hatasi!\n");
    } else {
        jerry_value_t res = jerry_run(parsed);
        if (jerry_value_is_exception(res)) {
            fprintf(stderr, "JS runtime hatasi!\n");
        }
        jerry_value_free(res);
    }
    jerry_value_free(parsed);
    jerry_cleanup();
    free(code);

    SDL_DestroyTexture(g_tex);
    SDL_DestroyRenderer(g_ren);
    SDL_DestroyWindow(g_win);
    SDL_Quit();
    return 0;
}
