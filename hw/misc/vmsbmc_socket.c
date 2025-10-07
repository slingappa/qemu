#include "qemu/osdep.h"
#include "qemu/host-utils.h"
#include "qemu/sockets.h"
#include <sys/socket.h>
#include <sys/un.h>
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/base64.h"
#include "qemu/main-loop.h"
#include "system/runstate.h"
#include "vmsbmc_init.h"
#include <stdarg.h>
#include <stdio.h>
#include "vmsbmc_init.h"
#include <vmsbmc.h>
#include <vmsbmc_env.h>

#define MAX_BUF_LEN	(4 * 1024)
#define DATA_BUFFER MAX_BUF_LEN
#define MAX_CONNECTIONS 10
#define IR_MASTER_SOCK  "/tmp/master-socket"
#define IR_SLAVE_SOCK  "/tmp/slave-socket"
#define SERVER_LISTEN_BACKLOG 10
#define MAX_RETRIES	(16)

static int connect_ri2c_socket(const char *socket_path)
{
    int sockfd = -1;
    int retries = MAX_RETRIES;
    struct sockaddr_un addr;

    sockfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);

    /* Connect to the ri2c socket */
    while (connect(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0 &&
        retries--) {

        EPRINTF("connect_ri2c_socket: connect err, retrying: %s, retries: %d \r",
            socket_path, retries);
        if(retries <= 0) {
            EPRINTF("connect_ri2c_socket: connection error, giving up.. \r");
            return -1;
        }
        usleep(1000);
    }

    DPRINTF("connect_ri2c_socket: connected : %s\n", socket_path);

    return sockfd;
}

/* Function to read the ri2c response */
static void read_ri2c_response(int sockfd, char *response)
{
    char buffer[MAX_BUF_LEN];
    ssize_t bytes_read = read(sockfd, buffer, sizeof(buffer) - 1);

    if (bytes_read < 0) {
        perror("read");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    buffer[bytes_read] = '\0';
    DPRINTF("ri2c Response: %s\n", buffer);
    memcpy(response, &buffer, bytes_read);
}

/* Function to send a command to the ri2c socket */
static void send_ri2c_command(int sockfd, const char *command)
{
    DPRINTF("Sending ri2c command: %s\n", command);
    if (write(sockfd, command, strlen(command)) < 0) {
        perror("write");
        close(sockfd);
        exit(EXIT_FAILURE);
    }
    DPRINTF("Sent!\n");
}

static char *get_token(char *_ar, int _tok, char **msg)
{
    int tok = 0;
    char *arr = _ar;

    char *token = strtok(arr, "\"");
    while (token) {

        DPRINTF("%d: token: %s len: %ld\n", tok, token, strlen(token));

        if (tok == _tok) {
            /* found message*/
            *msg = token;
            return NULL;
        }

        token = strtok(NULL, "\"");
        tok++;
    }

    return NULL;
}

static void decode_b2p_packet(char *resp, void **cresp)
{
    char *msg = NULL;
    size_t outlen;

    /**
     * get message in base64
     * sample : {"execute":"vt-ri2c","arguments": {"message":
     * "AAAAAAAAAAAAAAAAAA==","op":0}}
     */
    get_token(resp, 9, &msg);
    if (!msg)
        return;

    DPRINTF("decode_b2p_packet: tokens, msg: %s\n", msg);
    if (strlen((char *)msg)) {
        *cresp = qbase64_decode(msg, strlen(msg), &outlen, NULL);
    }
}

static int recv_ri2c_cmd(const char *ri2c_socket_path, int qcmd, char *cmd,
                        int clen, char *resp)
{
    int sockfd = connect_ri2c_socket(ri2c_socket_path);
    char response[MAX_BUF_LEN];

    memset(&response, 0, sizeof(response));

    /* Read the response to the shutdown/reboot/power-on command */
    read_ri2c_response(sockfd, response);
    DPRINTF("recv_ri2c_cmd: sock: %s, response: %s\n", ri2c_socket_path,
            response);
    memcpy(resp, &response, strlen((const char *)&response));

    close(sockfd);
    return 0;
}

int send_ri2c_cmd(char *ri2c_socket_path, int qcmd, char *cmd, int clen,
                 char *resp, int get_resp)
{
    int sockfd = connect_ri2c_socket(ri2c_socket_path);
    char *cmd_base64 = NULL;
    char json_cmd[MAX_BUF_LEN];
    char response[MAX_BUF_LEN];

    if (sockfd < 0) {
        EPRINTF("send_ri2c_cmd: NOT Sending ri2c command: %d\n", qcmd);
        return -1;
    }
    cmd_base64 = qbase64_encode((uint8_t *)cmd, clen);

    if (cmd_base64 == NULL) {
        EPRINTF("send_ri2c_cmd: NOT Sending ri2c command: %d\n", qcmd);
        return -1;
    } else {
        DPRINTF("send_ri2c_cmd: Sending ri2c: socket: %s,"
                " command: %d, base64 str: %s\n",
                ri2c_socket_path, qcmd, cmd_base64);
    }

    /* send cmd */
    sprintf(json_cmd,
    "{\"execute\":\"vt-ri2c\",\"arguments\":"
    " {\"message\": \"%s\",\"op\":%d}}\n",
        cmd_base64, qcmd);

    send_ri2c_command(sockfd, json_cmd);

    /* close the socket */
    close(sockfd);

    /* free base64 buffer*/
    g_free(cmd_base64);

    if (get_resp) {
        memset(&response, 0, sizeof(response));

        /* Read the response to the shutdown/reboot/power-on command */
        recv_ri2c_cmd(get_p2b_wire_data(), qcmd, cmd, clen, resp);
        memcpy(resp, &response, strlen((const char *)&response));
    }

    return 0;
}

static void dump_cmd(const char *fn, int ln, struct vmsbmc_message *msg)
{
#ifdef DEBUG
    char *ptr = (char *)msg;
    int i;

    DPRINTF("Message at %s:%d:\n", fn, ln);
    DPRINTF("Header : id: %x, dlen: %x\n", msg->header.id, msg->header.dlen);
    for (i = 0; i < sizeof(msg->header); i++) {
        printf("0x%02x ", ptr[i] & 0xFF);
    }

    DPRINTF("\nData :\n");
    for (i = 0; i < msg->header.dlen; i++) {
        printf("0x%02x ", msg->data[i] & 0xFF);
    }
    printf("\n");
#endif
}

int send_msg_on_socket(const char *sock, struct vmsbmc_message *msg)
{
    int clen;
    char resp[MAX_BUF_LEN];

    dump_cmd(__func__, __LINE__, msg);

    clen = sizeof(struct vmsbmc_message_header) + msg->header.dlen;
    /* send the data over the wire*/
    send_ri2c_cmd((char *)sock, msg->header.id, (char *)msg, clen,
                 (char *)&resp, 0);

    /* clear the buffer*/
    /* memset(buf, 0, cmd->dlen + CMD_MDATA_LEN); */

    return 0;
}

int hal_xport_phys_write(const char *wire_data, struct vmsbmc_message *msg)
{
    const char *sock_name = wire_data;

    return send_msg_on_socket(sock_name, msg);
}

void vmbmc_append_q_message(struct vmsbmc_trans_priv *trans_priv, void *msg)
{
    struct vmsbmc_message *cresp = NULL;

    decode_b2p_packet(msg, (void **)&cresp);

    dump_cmd(__func__, __LINE__, cresp);

    if (cresp) {

        if (trans_priv->channel_id == VMSBMC_CHANNEL_P2B) {
            process_bmc_req(cresp, trans_priv->drv_data);
        } else if (trans_priv->channel_id == VMSBMC_CHANNEL_B2P) {
            vmsbmc_queue_enqueue(trans_priv->q, (char *)cresp,
                                 (cresp->header.dlen + sizeof(cresp->header)));
        }

        vmsbmc_env_free(cresp);
    }
}

const char *get_p2b_wire_data(void)
{
    return IR_SLAVE_SOCK;
}

const char *get_b2p_wire_data(void)
{
    return IR_MASTER_SOCK;
}

void *listen_socket(void *p)
{
    int server_socket;
    struct vmsbmc_trans_priv *trans_priv = p;
    struct sockaddr_un addr;
    fd_set read_fd_set;
    struct sockaddr_in new_addr;
    int server_fd, new_fd, ret_val, i;
    socklen_t addrlen;
    char buf[DATA_BUFFER];
    int all_connections[MAX_CONNECTIONS];
    const char *sock_name = trans_priv->drv_data ?
        get_p2b_wire_data() : get_b2p_wire_data() ;

    DPRINTF("\nlisten_socket: Server: socket: %s\n", sock_name);

    server_socket = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_socket < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    vmsbmc_env_strncpy(addr.sun_path, sock_name, sizeof(addr.sun_path) - 1);

    unlink(sock_name);
    /* Connect to the ri2c socket */
    if (bind(server_socket, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind err: ");
        return NULL;
    }

    listen(server_socket, 32);

    server_fd = server_socket;

    if (server_fd == -1) {
        EPRINTF("listen_socket: Failed to create a server\n");
        return NULL;
    }

    /* Initialize all_connections and set the first entry to server fd */
    for (i = 0; i < MAX_CONNECTIONS; i++) {
        all_connections[i] = -1;
    }
    all_connections[0] = server_fd;

    while (1) {
        FD_ZERO(&read_fd_set);
        /* Set the fd_set before passing it to the select call */
        for (i = 0; i < MAX_CONNECTIONS; i++) {
            if (all_connections[i] >= 0) {
                FD_SET(all_connections[i], &read_fd_set);
            }
        }

        /* Invoke select() and then wait! */
        ret_val = select(FD_SETSIZE, &read_fd_set, NULL, NULL, NULL);

        /* select() woke up. Identify the fd that has events */
        if (ret_val >= 0) {
            /* Check if the fd with event is the server fd */
            if (FD_ISSET(server_fd, &read_fd_set)) {
                /* accept the new connection */
                new_fd = accept(server_fd, (struct sockaddr *)&new_addr,
                                &addrlen);
                if (new_fd >= 0) {
                    for (i = 0; i < MAX_CONNECTIONS; i++) {
                        if (all_connections[i] < 0) {
                            all_connections[i] = new_fd;
                            break;
                        }
                    }
                } else {
                    EPRINTF("listen_socket: accept failed [%s]\n",
                            strerror(errno));
                }

                ret_val--;

                if (!ret_val) {
                    continue;
                }
            }

            /* Check if the fd with event is a non-server fd */
            for (i = 1 ; i < MAX_CONNECTIONS; i++) {
                if ((all_connections[i] > 0) &&
                    (FD_ISSET(all_connections[i], &read_fd_set))) {
                    /* read incoming data */
                    ret_val = recv(all_connections[i], buf, DATA_BUFFER, 0);
                    if (ret_val == 0) {
                        close(all_connections[i]);
                        all_connections[i] = -1; /* Connection is now closed */
                    }
                    if (ret_val > 0) {

                        DPRINTF("socket: %s, RX data (len %d bytes, fd: %d):"
                                " %s\n",
                               sock_name, ret_val,
                               all_connections[i], buf);

                        vmbmc_append_q_message(trans_priv, &buf);

                    }
                    if (ret_val == -1) {
                        EPRINTF("recv() failed for fd: %d [%s]\n",
                               all_connections[i], strerror(errno));
                        break;
                    }
                }

                ret_val--;

                if (!ret_val) {
                    continue;
                }

            } /* for-loop */
        } /* (ret_val >= 0) */
    } /* while(1) */

    /* Last step: Close all the sockets */
    for (i = 0; i < MAX_CONNECTIONS; i++) {
        if (all_connections[i] > 0) {
            close(all_connections[i]);
        }
    }

    return NULL;
}
