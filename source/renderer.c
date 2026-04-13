#include "renderer.h"
#include "font_atlas.h"
#include "keyboard.h"
#include <stdlib.h>
#include <string.h>

/* ────────────────────────────────────────────
   ビットマップフォント描画
   ──────────────────────────────────────────── */

static u32 rgba_to_c2d(uint32_t rgba) {
    return C2D_Color32((rgba>>24)&0xff,(rgba>>16)&0xff,(rgba>>8)&0xff,rgba&0xff);
}

/* 半角グリフ描画 */
static void draw_glyph(float fx, float fy, float z,
                       int glyph_idx, u32 color) {
    if (glyph_idx < 0 || glyph_idx >= FONT_NGLYPHS) return;
    const uint8_t *rows = font_glyphs[glyph_idx];
    for (int row = 0; row < FA_CELL_H; row++) {
        uint8_t bits = rows[row];
        if (!bits) continue;
        int col = 0;
        while (col < FA_CELL_W) {
            if (bits & (1 << (FA_CELL_W - 1 - col))) {
                int start = col;
                while (col < FA_CELL_W && (bits & (1 << (FA_CELL_W - 1 - col))))
                    col++;
                C2D_DrawRectSolid(fx + start, fy + row, z,
                                  col - start, 1, color);
            } else col++;
        }
    }
}

/* 全角グリフ描画 (2セル幅) */
static void draw_wide_glyph(float fx, float fy, float z,
                            int glyph_idx, u32 color) {
    if (glyph_idx < 0 || glyph_idx >= FONT_WIDE_NGLYPHS) return;
    const uint16_t *rows = font_wide_glyphs[glyph_idx];
    int wide = FA_CELL_W * 2;
    for (int row = 0; row < FA_CELL_H; row++) {
        uint16_t bits = rows[row];
        if (!bits) continue;
        int col = 0;
        while (col < wide) {
            if (bits & (1 << (wide - 1 - col))) {
                int start = col;
                while (col < wide && (bits & (1 << (wide - 1 - col))))
                    col++;
                C2D_DrawRectSolid(fx + start, fy + row, z,
                                  col - start, 1, color);
            } else col++;
        }
    }
}

/* ── renderer_init / free ── */
renderer_t *renderer_init(C3D_RenderTarget *top, C3D_RenderTarget *bot) {
    renderer_t *r = calloc(1, sizeof(renderer_t));
    if (!r) return NULL;
    r->top = top; r->bot = bot;
    r->top_cols = 400 / FONT_CELL_W;   /* 66 */
    r->top_rows = 240 / FONT_CELL_H;   /* 20 */
    return r;
}

void renderer_free(renderer_t *r) { free(r); }

/* ────────────────────────────────────────────
   ターミナル描画 (2パス: 背景→グリフ)
   ──────────────────────────────────────────── */
void renderer_draw_terminal(renderer_t *r, terminal_t *term) {
    if (!r || !term) return;

    int cols = (term->cols < r->top_cols) ? term->cols : r->top_cols;
    int rows = (term->rows < r->top_rows) ? term->rows : r->top_rows;
    float cw = FONT_CELL_W, ch = FONT_CELL_H;

    /* パス1: 背景 + カーソル */
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            term_cell_t c = terminal_get_cell(term, x, y);
            float fx = x * cw, fy = y * ch;
            if (c.bg != 0x1e1e2eff)
                C2D_DrawRectSolid(fx, fy, 0.1f, cw, ch, rgba_to_c2d(c.bg));
            if (x == term->cur_x && y == term->cur_y && term->cursor_visible)
                C2D_DrawRectSolid(fx, fy, 0.2f, cw, ch, C2D_Color32(0xcd,0xd6,0xf4,0x99));
        }
    }

    /* パス2: グリフ (背景の上に重ねる) */
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            term_cell_t c = terminal_get_cell(term, x, y);
            if (c.flags & CELL_FLAG_WIDE_CONT) continue;  /* 後続セルはスキップ */
            if (c.codepoint <= 0x20) continue;
            u32 fg = rgba_to_c2d(c.fg);
            if (c.flags & CELL_FLAG_WIDE) {
                int gi = font_wide_glyph_index(c.codepoint);
                if (gi >= 0)
                    draw_wide_glyph(x * cw, y * ch, 0.3f, gi, fg);
                else
                    /* wide テーブルにない → narrow グリフで代用 */
                    draw_glyph(x * cw, y * ch, 0.3f, font_glyph_index(c.codepoint), fg);
            } else {
                draw_glyph(x * cw, y * ch, 0.3f, font_glyph_index(c.codepoint), fg);
            }
        }
    }
}

/* ────────────────────────────────────────────
   タッチキーボード
   ──────────────────────────────────────────── */
#define KW  24
#define KH  34
#define KGX  2
#define KGY  4
#define KSX (KW+KGX)
#define KSY (KH+KGY)
#define KX0  4
#define KY0 20   /* ショートカット行(高さ17px)の下 */
#define KX(col)  (KX0 + (col)*KSX)
#define KY(row)  (KY0 + (row)*KSY)

/* ── Ctrl ショートカット行 (上部固定) ── */
#define SK_H  16
#define SK_Y   1
#define SK_W  30  /* (320 - 10*2) / 10 = 30 */
#define SK_SX 32  /* 30 + 2gap */

typedef struct {
    float x, y, w, h;
    const char *label;
    const char *normal;
    const char *shifted;
    int toggle_id;
} tk_key_t;

/* Ctrl ショートカットキー */
typedef struct { float x; const char *label; const char *seq; } sk_key_t;
static const sk_key_t sk_keys[] = {
    {SK_SX*0, "^C", "\x03"},
    {SK_SX*1, "^D", "\x04"},
    {SK_SX*2, "^Z", "\x1a"},
    {SK_SX*3, "^A", "\x01"},
    {SK_SX*4, "^L", "\x0c"},
    {SK_SX*5, "^R", "\x12"},
    {SK_SX*6, "^U", "\x15"},
    {SK_SX*7, "^W", "\x17"},
    {SK_SX*8, "PgU", "\x1b[5~"},
    {SK_SX*9, "PgD", "\x1b[6~"},
};
#define SK_NKEYS ((int)(sizeof(sk_keys)/sizeof(sk_keys[0])))

#define KEY(col,row,span,lbl,n,s,tid) \
    { KX(col), KY(row), (span)*KSX-KGX, KH, lbl, n, s, tid }

static const tk_key_t tk_keys[] = {
    KEY( 0,0,1,"Esc","\x1b","\x1b",-1),
    KEY( 1,0,1,"1",  "1",  "!",   -1), KEY( 2,0,1,"2","2","@",-1),
    KEY( 3,0,1,"3",  "3",  "#",   -1), KEY( 4,0,1,"4","4","$",-1),
    KEY( 5,0,1,"5",  "5",  "%",   -1), KEY( 6,0,1,"6","6","^",-1),
    KEY( 7,0,1,"7",  "7",  "&",   -1), KEY( 8,0,1,"8","8","*",-1),
    KEY( 9,0,1,"9",  "9",  "(",   -1), KEY(10,0,1,"0","0",")",-1),
    KEY(11,0,1,"<-", "\x7f","\x7f",-1),

    KEY( 0,1,1,"Tab","\t", "\t",  -1),
    KEY( 1,1,1,"q",  "q",  "Q",   -1), KEY( 2,1,1,"w","w","W",-1),
    KEY( 3,1,1,"e",  "e",  "E",   -1), KEY( 4,1,1,"r","r","R",-1),
    KEY( 5,1,1,"t",  "t",  "T",   -1), KEY( 6,1,1,"y","y","Y",-1),
    KEY( 7,1,1,"u",  "u",  "U",   -1), KEY( 8,1,1,"i","i","I",-1),
    KEY( 9,1,1,"o",  "o",  "O",   -1), KEY(10,1,1,"p","p","P",-1),
    KEY(11,1,1,"Del","\x1b[3~","\x1b[3~",-1),

    KEY( 0,2,1,"Ctl","",   "",     1),
    KEY( 1,2,1,"a",  "a",  "A",   -1), KEY( 2,2,1,"s","s","S",-1),
    KEY( 3,2,1,"d",  "d",  "D",   -1), KEY( 4,2,1,"f","f","F",-1),
    KEY( 5,2,1,"g",  "g",  "G",   -1), KEY( 6,2,1,"h","h","H",-1),
    KEY( 7,2,1,"j",  "j",  "J",   -1), KEY( 8,2,1,"k","k","K",-1),
    KEY( 9,2,1,"l",  "l",  "L",   -1), KEY(10,2,1,";",";",":",-1),
    KEY(11,2,1,"Ret","\r", "\r",  -1),

    KEY( 0,3,1,"Sft","",   "",     0),
    KEY( 1,3,1,"z",  "z",  "Z",   -1), KEY( 2,3,1,"x","x","X",-1),
    KEY( 3,3,1,"c",  "c",  "C",   -1), KEY( 4,3,1,"v","v","V",-1),
    KEY( 5,3,1,"b",  "b",  "B",   -1), KEY( 6,3,1,"n","n","N",-1),
    KEY( 7,3,1,"m",  "m",  "M",   -1), KEY( 8,3,1,",",",","<",-1),
    KEY( 9,3,1,".",  ".",  ">",   -1), KEY(10,3,1,"/","/","?",-1),
    KEY(11,3,1,"^",  "\x1b[A","\x1b[A",-1),

    KEY( 0,4,1,"-",  "-",  "_",   -1), KEY( 1,4,1,"=","=","+",-1),
    KEY( 2,4,1,"[",  "[",  "{",   -1),
    KEY( 3,4,4,"SPC"," ",  " ",   -1),
    KEY( 7,4,1,"]",  "]",  "}",   -1), KEY( 8,4,1,"'","'","\"",-1),
    KEY( 9,4,1,"<",  "\x1b[D","\x1b[D",-1),
    KEY(10,4,1,"v",  "\x1b[B","\x1b[B",-1),
    KEY(11,4,1,">",  "\x1b[C","\x1b[C",-1),
};
#define TK_NKEYS ((int)(sizeof(tk_keys)/sizeof(tk_keys[0])))

static void draw_key_label(const tk_key_t *k, u32 fg) {
    if (!k->label || !k->label[0]) return;
    const char *s = k->label;
    float tx = k->x + 1;
    float ty = k->y + 2;
    while (*s) {
        int gi = font_glyph_index((unsigned char)*s);
        draw_glyph(tx, ty, 0.2f, gi, fg);
        tx += FA_CELL_W;
        s++;
    }
}

void renderer_draw_keyboard(renderer_t *r, keyboard_t *kbd) {
    if (!r) return;
    int sh = kbd ? kbd->tk_shift : 0;
    int ct = kbd ? kbd->tk_ctrl  : 0;

    /* ショートカット行 */
    for (int i = 0; i < SK_NKEYS; i++) {
        const sk_key_t *k = &sk_keys[i];
        u32 bg = C2D_Color32(0x1e,0x1e,0x3e,0xff);
        u32 fg = C2D_Color32(0xf3,0x8b,0xa8,0xff);  /* red accent */
        C2D_DrawRectSolid(k->x, SK_Y, 0.1f, SK_W, SK_H, bg);
        const char *s = k->label;
        float tx = k->x + 1;
        float ty = SK_Y + (SK_H - FA_CELL_H) / 2.0f;
        while (*s) {
            int gi = font_glyph_index((unsigned char)*s);
            draw_glyph(tx, ty, 0.2f, gi, fg);
            tx += FA_CELL_W;
            s++;
        }
    }

    for (int i = 0; i < TK_NKEYS; i++) {
        const tk_key_t *k = &tk_keys[i];
        u32 bg, fg;
        if (k->toggle_id >= 0) {
            int on = (k->toggle_id == 0) ? sh : ct;
            bg = on ? C2D_Color32(0x89,0xb4,0xfa,0xff)
                    : C2D_Color32(0x45,0x47,0x5a,0xff);
            fg = on ? C2D_Color32(0x1e,0x1e,0x2e,0xff)
                    : C2D_Color32(0xcd,0xd6,0xf4,0xff);
        } else {
            bg = C2D_Color32(0x31,0x32,0x44,0xff);
            fg = C2D_Color32(0xcd,0xd6,0xf4,0xff);
        }
        C2D_DrawRectSolid(k->x, k->y, 0.1f, k->w, k->h, bg);
        draw_key_label(k, fg);
    }
}

/* ── タッチ → 入力 ── */
const char *renderer_keyboard_touch(keyboard_t *kbd, int tx, int ty) {
    if (!kbd) return NULL;
    /* ショートカット行タッチ判定 */
    if (ty >= SK_Y && ty < SK_Y + SK_H) {
        for (int i = 0; i < SK_NKEYS; i++) {
            const sk_key_t *k = &sk_keys[i];
            if (tx >= k->x && tx < k->x + SK_W) {
                int len = (int)strlen(k->seq);
                if (len >= (int)sizeof(kbd->input_buf)) len = (int)sizeof(kbd->input_buf)-1;
                memcpy(kbd->input_buf, k->seq, len);
                kbd->input_buf[len] = '\0';
                kbd->input_len = len;
                return kbd->input_buf;
            }
        }
        return NULL;
    }
    for (int i = 0; i < TK_NKEYS; i++) {
        const tk_key_t *k = &tk_keys[i];
        if (tx < k->x || tx >= k->x+k->w) continue;
        if (ty < k->y || ty >= k->y+k->h) continue;

        if (k->toggle_id == 0) { kbd->tk_shift ^= 1; return NULL; }
        if (k->toggle_id == 1) { kbd->tk_ctrl  ^= 1; return NULL; }

        const char *seq = kbd->tk_shift ? k->shifted : k->normal;
        if (!seq || !seq[0]) return NULL;

        kbd->input_len = 0; kbd->input_buf[0] = '\0';
        if (kbd->tk_ctrl) {
            char ch = seq[0];
            if (ch>='a'&&ch<='z') ch=ch-'a'+1;
            else if (ch>='A'&&ch<='Z') ch=ch-'A'+1;
            else ch=0;
            kbd->tk_ctrl = 0;
            if (ch) { kbd->input_buf[0]=ch; kbd->input_buf[1]='\0'; kbd->input_len=1; return kbd->input_buf; }
            return NULL;
        }
        int len=(int)strlen(seq);
        if(len>=(int)sizeof(kbd->input_buf)) len=(int)sizeof(kbd->input_buf)-1;
        memcpy(kbd->input_buf,seq,len); kbd->input_buf[len]='\0'; kbd->input_len=len;
        kbd->tk_shift=0;
        return kbd->input_buf;
    }
    return NULL;
}
