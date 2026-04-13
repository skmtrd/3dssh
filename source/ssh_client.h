#pragma once

typedef struct ssh_client_t ssh_client_t;

ssh_client_t *ssh_connect(const char *host, int port,
                          const char *user, const char *pass);
void          ssh_disconnect(ssh_client_t *ssh);
int           ssh_is_connected(ssh_client_t *ssh);
int           ssh_read(ssh_client_t *ssh, char *buf, int len);
int           ssh_write(ssh_client_t *ssh, const char *buf, int len);
void          ssh_set_pty_size(ssh_client_t *ssh, int cols, int rows);
