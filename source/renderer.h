#pragma once
#include <citro2d.h>
#include "terminal.h"
#include "keyboard.h"
#include "font_atlas.h"

/* ビットマップフォントのセルサイズ (gen_font.py と一致させること) */
#define FONT_CELL_W  6
#define FONT_CELL_H  12

typedef struct renderer_t {
    C3D_RenderTarget *top;
    C3D_RenderTarget *bot;
    int top_cols;   /* 400 / FONT_CELL_W = 66 */
    int top_rows;   /* 240 / FONT_CELL_H = 20 */
} renderer_t;

renderer_t *renderer_init(C3D_RenderTarget *top, C3D_RenderTarget *bot);
void        renderer_free(renderer_t *r);
void        renderer_draw_terminal(renderer_t *r, terminal_t *term);
void        renderer_draw_keyboard(renderer_t *r, keyboard_t *kbd);
const char *renderer_keyboard_touch(keyboard_t *kbd, int tx, int ty);
