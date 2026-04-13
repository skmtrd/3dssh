#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <string.h>

#include "terminal.h"
#include "renderer.h"
#include "keyboard.h"
#include "ssh_client.h"

#define SOC_ALIGN       0x1000
#define SOC_BUFFERSIZE  0x100000
#define CONN_STACK_SIZE 0x10000

/* ─── 接続スレッド ─── */
typedef enum { CONN_IDLE=0, CONN_CONNECTING, CONN_DONE, CONN_FAILED } conn_state_t;
typedef struct { char host[128]; char user[64]; char pass[128]; int port; } conn_params_t;

static volatile conn_state_t conn_state  = CONN_IDLE;
static ssh_client_t         *conn_result = NULL;
static conn_params_t         conn_params;

/* UTF-8 マルチバイト文字がSSH受信バッファ境界で分断されないようにフラグメントを保持 */
static char utf8_frag[4];
static int  utf8_frag_len = 0;

static void conn_thread_func(void *arg) {
    (void)arg;
    conn_result = ssh_connect(conn_params.host, conn_params.port,
                              conn_params.user, conn_params.pass);
    conn_state = conn_result ? CONN_DONE : CONN_FAILED;
}

/* ─── swkbd ─── */
static int ask_text(const char *hint, char *out, size_t len, int hidden) {
    SwkbdState kbd;
    swkbdInit(&kbd, SWKBD_TYPE_NORMAL, 2, (int)(len-1));
    swkbdSetHintText(&kbd, hint);
    if (hidden) swkbdSetPasswordMode(&kbd, SWKBD_PASSWORD_HIDE_DELAY);
    return swkbdInputText(&kbd, out, (int)len) == SWKBD_BUTTON_CONFIRM ? 1 : 0;
}

/* ─── ターミナルサイズ ─── */
#define TERM_COLS (400 / FONT_CELL_W)   /* 66 */
#define TERM_ROWS (240 / FONT_CELL_H)   /* 20 */

/* ─── main ─── */
int main(void) {
    u32          *soc_buf  = NULL;
    terminal_t   *term     = NULL;
    renderer_t   *renderer = NULL;
    keyboard_t   *kbd      = NULL;
    ssh_client_t *ssh      = NULL;
    bool          soc_init = false;
    Thread        conn_thr = NULL;

    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(32768);  /* ビットマップフォントで矩形数が増えるため拡張 */
    C2D_Prepare();

    C3D_RenderTarget *top = C2D_CreateScreenTarget(GFX_TOP,    GFX_LEFT);
    C3D_RenderTarget *bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

    soc_buf = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    if (soc_buf && R_SUCCEEDED(socInit(soc_buf, SOC_BUFFERSIZE)))
        soc_init = true;

    term     = terminal_init(TERM_COLS, TERM_ROWS);
    renderer = renderer_init(top, bot);
    kbd      = keyboard_init();
    if (!term || !renderer || !kbd) goto cleanup;

    /* デフォルト接続先 */
    #define DEFAULT_HOST "192.168.0.78"
    #define DEFAULT_USER "skmtrd"
    #define DEFAULT_PASS "Game0223"
    #define DEFAULT_PORT 22

    terminal_write(term, "3DS SSH Client\r\n");
    terminal_write(term, soc_init ? "Network: OK\r\n" : "Network: FAILED\r\n");
    terminal_write(term, "START=Reconnect  SELECT=swkbd\r\n");

    /* 起動時に自動接続 */
    if (soc_init) {
        strncpy(conn_params.host, DEFAULT_HOST, sizeof(conn_params.host)-1);
        strncpy(conn_params.user, DEFAULT_USER, sizeof(conn_params.user)-1);
        strncpy(conn_params.pass, DEFAULT_PASS, sizeof(conn_params.pass)-1);
        conn_params.port = DEFAULT_PORT;
        conn_result = NULL; conn_state = CONN_CONNECTING;
        terminal_write(term, "Connecting " DEFAULT_HOST "...\r\n");
        conn_thr = threadCreate(conn_thread_func, NULL, CONN_STACK_SIZE, 0x30, -2, false);
    }

    static int scroll_timer = 0;
    while (aptMainLoop()) {
        hidScanInput();
        u32 held = hidKeysHeld();
        u32 down = hidKeysDown();

        /* ── サークルパッドでスクロール ── */
        {
            circlePosition cpad;
            hidCircleRead(&cpad);
            if (cpad.dy > 50 || cpad.dy < -50) {
                if (++scroll_timer >= 6) {
                    scroll_timer = 0;
                    terminal_scroll_view(term, cpad.dy > 0 ? 1 : -1);
                }
            } else {
                scroll_timer = 0;
            }
        }

        /* ── START: 再接続/切断 ── */
        if (down & KEY_START) {
            if (ssh && ssh_is_connected(ssh)) {
                ssh_disconnect(ssh); ssh = NULL;
                conn_state = CONN_IDLE;
                terminal_write(term, "\r\n[Disconnected]\r\n");
            } else if (conn_state == CONN_CONNECTING) {
                /* 接続中は無視 */
            } else if (!soc_init) {
                terminal_write(term, "No network!\r\n");
            } else {
                /* デフォルト設定で再接続 */
                conn_result = NULL; conn_state = CONN_CONNECTING;
                terminal_write(term, "Reconnecting...\r\n");
                conn_thr = threadCreate(conn_thread_func, NULL, CONN_STACK_SIZE, 0x30, -2, false);
            }
        }

        /* ── 接続完了チェック ── */
        if (conn_state == CONN_DONE) {
            ssh = conn_result; conn_result = NULL; conn_state = CONN_IDLE;
            if (conn_thr) { threadJoin(conn_thr,U64_MAX); threadFree(conn_thr); conn_thr=NULL; }
            terminal_write(term, "Connected!\r\n");
            ssh_set_pty_size(ssh, TERM_COLS, TERM_ROWS);
        } else if (conn_state == CONN_FAILED) {
            conn_state = CONN_IDLE;
            if (conn_thr) { threadJoin(conn_thr,U64_MAX); threadFree(conn_thr); conn_thr=NULL; }
            terminal_write(term, "Connection FAILED\r\n");
        }

        /* ── SSH 受信 ── */
        if (ssh && ssh_is_connected(ssh)) {
            char raw[2048];
            int n = ssh_read(ssh, raw, (int)(sizeof(raw)));
            if (n > 0) {
                /* 前回の不完全なUTF-8フラグメントと結合 */
                char buf[4 + 2048];
                int total;
                if (utf8_frag_len > 0) {
                    __builtin_memcpy(buf, utf8_frag, utf8_frag_len);
                    __builtin_memcpy(buf + utf8_frag_len, raw, n);
                    total = utf8_frag_len + n;
                    utf8_frag_len = 0;
                } else {
                    __builtin_memcpy(buf, raw, n);
                    total = n;
                }
                /* 末尾の不完全なUTF-8シーケンスを次回へ持ち越し */
                int valid_end = total;
                for (int j = total - 1; j >= total - 3 && j >= 0; j--) {
                    unsigned char b = (unsigned char)buf[j];
                    if (b >= 0xc0) {
                        int seq_len = (b < 0xe0) ? 2 : (b < 0xf0) ? 3 : 4;
                        if (total - j < seq_len) {
                            utf8_frag_len = total - j;
                            __builtin_memcpy(utf8_frag, buf + j, utf8_frag_len);
                            valid_end = j;
                        }
                        break;
                    } else if (b < 0x80) {
                        break; /* ASCII — フラグメントなし */
                    }
                }
                terminal_write_n(term, buf, valid_end);
            }
            else if (n < 0) {
                terminal_write(term, "\r\n[Closed]\r\n");
                ssh_disconnect(ssh); ssh = NULL;
            }
        }

        /* ── 物理ボタン入力 ── */
        {
            const char *input = keyboard_get_input(kbd, down, held);
            if (input && ssh && ssh_is_connected(ssh)) {
                terminal_scroll_view(term, -term->sb_offset); /* bottom へ */
                ssh_write(ssh, input, (int)strlen(input));
            }
        }

        /* ── タッチキーボード入力 ── */
        if (down & KEY_TOUCH) {
            touchPosition touch;
            hidTouchRead(&touch);
            const char *input = renderer_keyboard_touch(kbd, touch.px, touch.py);
            if (input && ssh && ssh_is_connected(ssh)) {
                terminal_scroll_view(term, -term->sb_offset); /* bottom へ */
                ssh_write(ssh, input, (int)strlen(input));
            }
        }

        /* ── 描画 ── */
draw:
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

        C2D_TargetClear(top, C2D_Color32(0x1e,0x1e,0x2e,0xff));
        C2D_SceneBegin(top);
        renderer_draw_terminal(renderer, term);

        C2D_TargetClear(bot, C2D_Color32(0x18,0x18,0x25,0xff));
        C2D_SceneBegin(bot);
        renderer_draw_keyboard(renderer, kbd);

        C3D_FrameEnd(0);
    }

cleanup:
    if (conn_thr) { threadJoin(conn_thr,U64_MAX); threadFree(conn_thr); }
    if (ssh)      ssh_disconnect(ssh);
    if (kbd)      keyboard_free(kbd);
    if (renderer) renderer_free(renderer);
    if (term)     terminal_free(term);
    if (soc_init) socExit();
    if (soc_buf)  free(soc_buf);
    C2D_Fini(); C3D_Fini(); gfxExit();
    return 0;
}
