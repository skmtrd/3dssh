/*
 * ssh_client.c - libssh2 を使った SSH クライアント実装
 * 3DS (armv6k) + mbedTLS バックエンド
 */
#include "ssh_client.h"
#include <libssh2.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct ssh_client_t {
    int             sock;
    LIBSSH2_SESSION *session;
    LIBSSH2_CHANNEL *channel;
    int             connected;
};

static int tcp_connect(const char *host, int port) {
    struct hostent *he = gethostbyname(host);
    if (!he) return -1;

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return -1;

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port   = htons((unsigned short)port);
    memcpy(&addr.sin_addr, he->h_addr_list[0], (size_t)he->h_length);

    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        closesocket(sock);
        return -1;
    }
    return sock;
}

ssh_client_t *ssh_connect(const char *host, int port,
                           const char *user, const char *pass) {
    if (libssh2_init(0) != 0) return NULL;

    int sock = tcp_connect(host, port);
    if (sock < 0) {
        libssh2_exit();
        return NULL;
    }

    LIBSSH2_SESSION *session = libssh2_session_init();
    if (!session) {
        closesocket(sock);
        libssh2_exit();
        return NULL;
    }

    /* ノンブロッキングではなくブロッキングで動かす */
    libssh2_session_set_blocking(session, 1);

    if (libssh2_session_handshake(session, sock) != 0) {
        libssh2_session_free(session);
        closesocket(sock);
        libssh2_exit();
        return NULL;
    }

    /* パスワード認証 */
    if (libssh2_userauth_password(session, user, pass) != 0) {
        libssh2_session_disconnect(session, "Auth failed");
        libssh2_session_free(session);
        closesocket(sock);
        libssh2_exit();
        return NULL;
    }

    /* シェルチャンネルを開く */
    LIBSSH2_CHANNEL *channel = libssh2_channel_open_session(session);
    if (!channel) {
        libssh2_session_disconnect(session, "Channel open failed");
        libssh2_session_free(session);
        closesocket(sock);
        libssh2_exit();
        return NULL;
    }

    /* PTY リクエスト (xterm-256color) */
    /* truecolor を有効化（失敗しても続行） */
    libssh2_channel_setenv(channel, "COLORTERM", "truecolor");

    if (libssh2_channel_request_pty(channel, "xterm-256color") != 0) {
        libssh2_channel_close(channel);
        libssh2_channel_free(channel);
        libssh2_session_disconnect(session, "PTY failed");
        libssh2_session_free(session);
        closesocket(sock);
        libssh2_exit();
        return NULL;
    }

    /* シェル起動 */
    if (libssh2_channel_shell(channel) != 0) {
        libssh2_channel_close(channel);
        libssh2_channel_free(channel);
        libssh2_session_disconnect(session, "Shell failed");
        libssh2_session_free(session);
        closesocket(sock);
        libssh2_exit();
        return NULL;
    }

    /* ノンブロッキングに切り替え (読み書きをポーリング) */
    libssh2_session_set_blocking(session, 0);

    ssh_client_t *ssh = calloc(1, sizeof(ssh_client_t));
    if (!ssh) {
        libssh2_channel_close(channel);
        libssh2_channel_free(channel);
        libssh2_session_disconnect(session, "OOM");
        libssh2_session_free(session);
        closesocket(sock);
        libssh2_exit();
        return NULL;
    }

    ssh->sock      = sock;
    ssh->session   = session;
    ssh->channel   = channel;
    ssh->connected = 1;
    return ssh;
}

void ssh_disconnect(ssh_client_t *ssh) {
    if (!ssh) return;
    if (ssh->channel) {
        libssh2_channel_close(ssh->channel);
        libssh2_channel_free(ssh->channel);
    }
    if (ssh->session) {
        libssh2_session_disconnect(ssh->session, "Bye");
        libssh2_session_free(ssh->session);
    }
    if (ssh->sock >= 0) closesocket(ssh->sock);
    libssh2_exit();
    free(ssh);
}

int ssh_is_connected(ssh_client_t *ssh) {
    return ssh && ssh->connected;
}

int ssh_read(ssh_client_t *ssh, char *buf, int len) {
    if (!ssh || !ssh->connected) return -1;
    ssize_t n = libssh2_channel_read(ssh->channel, buf, (size_t)len);
    if (n == LIBSSH2_ERROR_EAGAIN) return 0;
    if (n < 0) {
        ssh->connected = 0;
        return -1;
    }
    if (libssh2_channel_eof(ssh->channel)) {
        ssh->connected = 0;
    }
    return (int)n;
}

int ssh_write(ssh_client_t *ssh, const char *buf, int len) {
    if (!ssh || !ssh->connected || len <= 0) return -1;
    int sent = 0;
    while (sent < len) {
        ssize_t n = libssh2_channel_write(ssh->channel,
                                          buf + sent,
                                          (size_t)(len - sent));
        if (n == LIBSSH2_ERROR_EAGAIN) break;
        if (n < 0) {
            ssh->connected = 0;
            return -1;
        }
        sent += (int)n;
    }
    return sent;
}

void ssh_set_pty_size(ssh_client_t *ssh, int cols, int rows) {
    if (!ssh || !ssh->connected || !ssh->channel) return;
    libssh2_channel_request_pty_size(ssh->channel, cols, rows);
}
