#pragma once
#include <3ds.h>

// 物理ボタンのキーマッピング
// A=Enter, B=Space, X=Tab, Y=Esc
// L=Ctrl, R=Alt (修飾キー)
// 上下左右=矢印キー
// SELECT で swkbd (ソフトウェアキーボード) 起動
// START は main.c で終了に使用

typedef struct keyboard_t {
    int    ctrl_held;   /* 物理 L ボタン */
    int    alt_held;    /* 物理 R ボタン */
    int    tk_shift;    /* タッチキーボード Shift トグル */
    int    tk_ctrl;     /* タッチキーボード Ctrl トグル */
    char   input_buf[256];
    int    input_len;
} keyboard_t;

keyboard_t *keyboard_init(void);
void        keyboard_free(keyboard_t *kbd);

// キー入力を処理して送信文字列を返す (NULLなら入力なし)
const char *keyboard_get_input(keyboard_t *kbd, u32 keys_down, u32 keys_held);

// swkbd でテキスト入力ダイアログを表示
const char *keyboard_show_swkbd(keyboard_t *kbd, const char *hint);
