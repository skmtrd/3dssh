#include "keyboard.h"
#include <stdlib.h>
#include <string.h>

/*
 * 3DS ボタンマッピング:
 *   A        = Enter
 *   B        = Space
 *   X        = Tab
 *   Y        = Esc
 *   ZL       = Backspace
 *   ZR       = Delete
 *   十字キー  = 矢印キー
 *   SELECT   = swkbd でテキスト入力
 *   L (修飾) + A = Ctrl+C (割り込み)
 *   L (修飾) + B = Ctrl+D (EOF)
 *   L (修飾) + X = Ctrl+Z (サスペンド)
 *   L (修飾) + Y = Ctrl+L (画面クリア)
 *   L (修飾) + 上 = Ctrl+P (履歴前)
 *   L (修飾) + 下 = Ctrl+N (履歴次)
 *   L (修飾) + 左 = Ctrl+B (1文字戻る)
 *   L (修飾) + 右 = Ctrl+F (1文字進む)
 */

keyboard_t *keyboard_init(void) {
    keyboard_t *kbd = calloc(1, sizeof(keyboard_t));
    return kbd;
}

void keyboard_free(keyboard_t *kbd) {
    free(kbd);
}

const char *keyboard_get_input(keyboard_t *kbd, u32 keys_down, u32 keys_held) {
    kbd->input_len = 0;
    kbd->input_buf[0] = '\0';

    kbd->ctrl_held = (keys_held & KEY_L) ? 1 : 0;
    kbd->alt_held  = (keys_held & KEY_R) ? 1 : 0;

    // swkbd 起動 (SELECT)
    if (keys_down & KEY_SELECT) {
        return keyboard_show_swkbd(kbd, "Input");
    }

    // L 修飾キー + ボタン → Ctrl 文字
    if (kbd->ctrl_held && keys_down) {
        if (keys_down & KEY_A) {           // Ctrl+C
            kbd->input_buf[0] = 0x03; kbd->input_len = 1;
        } else if (keys_down & KEY_B) {    // Ctrl+D
            kbd->input_buf[0] = 0x04; kbd->input_len = 1;
        } else if (keys_down & KEY_X) {    // Ctrl+Z
            kbd->input_buf[0] = 0x1a; kbd->input_len = 1;
        } else if (keys_down & KEY_Y) {    // Ctrl+L
            kbd->input_buf[0] = 0x0c; kbd->input_len = 1;
        } else if (keys_down & KEY_DUP) {   // Ctrl+P
            kbd->input_buf[0] = 0x10; kbd->input_len = 1;
        } else if (keys_down & KEY_DDOWN) { // Ctrl+N
            kbd->input_buf[0] = 0x0e; kbd->input_len = 1;
        } else if (keys_down & KEY_DLEFT) { // Ctrl+B
            kbd->input_buf[0] = 0x02; kbd->input_len = 1;
        } else if (keys_down & KEY_DRIGHT) { // Ctrl+F
            kbd->input_buf[0] = 0x06; kbd->input_len = 1;
        }
        goto done;
    }

    // 通常ボタン
    if (keys_down & KEY_A) {
        kbd->input_buf[0] = '\r'; kbd->input_len = 1;
    } else if (keys_down & KEY_B) {
        kbd->input_buf[0] = ' '; kbd->input_len = 1;
    } else if (keys_down & KEY_X) {
        kbd->input_buf[0] = '\t'; kbd->input_len = 1;
    } else if (keys_down & KEY_Y) {
        kbd->input_buf[0] = 0x1b; kbd->input_len = 1;  // Esc
    } else if (keys_down & KEY_DUP) {
        kbd->input_buf[0] = 0x1b; kbd->input_buf[1] = '['; kbd->input_buf[2] = 'A';
        kbd->input_len = 3;
    } else if (keys_down & KEY_DDOWN) {
        kbd->input_buf[0] = 0x1b; kbd->input_buf[1] = '['; kbd->input_buf[2] = 'B';
        kbd->input_len = 3;
    } else if (keys_down & KEY_DRIGHT) {
        kbd->input_buf[0] = 0x1b; kbd->input_buf[1] = '['; kbd->input_buf[2] = 'C';
        kbd->input_len = 3;
    } else if (keys_down & KEY_DLEFT) {
        kbd->input_buf[0] = 0x1b; kbd->input_buf[1] = '['; kbd->input_buf[2] = 'D';
        kbd->input_len = 3;
    } else if (keys_down & KEY_ZL) {
        kbd->input_buf[0] = 0x7f; kbd->input_len = 1;  // Backspace
    } else if (keys_down & KEY_ZR) {
        kbd->input_buf[0] = 0x1b; kbd->input_buf[1] = '['; kbd->input_buf[2] = '3'; kbd->input_buf[3] = '~';
        kbd->input_len = 4;  // Delete
    }

done:
    if (kbd->input_len > 0) {
        kbd->input_buf[kbd->input_len] = '\0';
        return kbd->input_buf;
    }
    return NULL;
}

const char *keyboard_show_swkbd(keyboard_t *kbd, const char *hint) {
    SwkbdState swkbd;
    swkbdInit(&swkbd, SWKBD_TYPE_NORMAL, 2, 255);
    swkbdSetHintText(&swkbd, hint);
    swkbdSetButton(&swkbd, SWKBD_BUTTON_LEFT,  "Cancel", false);
    swkbdSetButton(&swkbd, SWKBD_BUTTON_RIGHT, "Send",   true);

    char buf[256];
    SwkbdButton btn = swkbdInputText(&swkbd, buf, sizeof(buf));

    if (btn == SWKBD_BUTTON_CONFIRM || btn == SWKBD_BUTTON_RIGHT) {
        strncpy(kbd->input_buf, buf, sizeof(kbd->input_buf) - 1);
        kbd->input_buf[sizeof(kbd->input_buf) - 1] = '\0';
        kbd->input_len = strlen(kbd->input_buf);
        if (kbd->input_len > 0)
            return kbd->input_buf;
    }
    return NULL;
}
