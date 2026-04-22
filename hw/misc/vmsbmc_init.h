#ifndef __VMSBMC_INIT_H
#define __VMSBMC_INIT_H

#include <vmsbmc.h>

#define VMSBMC_QUEUE_SIZE 4096
#define VMSBMC_MAX_MSG_SIZE 256

#define IR_VERBOSE 1

//#define DEBUG

#ifdef DEBUG
#define DPRINTF         vmsbmc_env_printf
#else
#define DPRINTF(msg...)
#endif

#define EPRINTF         vmsbmc_env_printf

/* log a message on stdout if verbose=1 */
#define IR_DEBUG(fmt, ...) do { \
    if (IR_VERBOSE) {         \
        printf(fmt, ## __VA_ARGS__); \
    }                                \
} while (0)

#define STR_SZ(x) (strlen(x) + 1)

#define FW_VER_ID0  1
#define FW_VER_ID1  2
#define FW_VER_ID2  3
#define FW_VER_ID3  4

#define FW_BUILD_ID0  1
#define FW_BUILD_ID1  2
#define FW_BUILD_ID2  3
#define FW_BUILD_ID3  4

#define MFC_MAJOR  1
#define MFC_MINOR  2

#define DEVID_MAJOR  1
#define DEVID_MINOR  2

#define CPU_SOCKET "SOCKET_0"
#define CPU_MFC "Ventana Micro"
#define CPU_PARTNUM "11112222"
#define CPU_SERIAL "33334444"
#define CPU_PROC_TYPE "CPU"
#define CPU_INSTR_SET "RISC-64"

#define DIMM_DATAWIDTH 32
#define DIMM_LOCATION "CPU_RAM_00"
#define DIMM_TYPE "DRAM"

/* A structure to represent a VMSBMC FIFO */
struct vmsbmc_queue {
         int qid;
         int front, rear, size;
         unsigned capacity;
         unsigned item_sz;
         void *lock;
         void *array;
};

struct vmsbmc_trans_priv {
        int channel_id;
        void *drv_data;
        struct vmsbmc_queue *q;
        const char *b2p_wire_data;
        const char *p2b_wire_data;
        struct vmsbmc_context *ctx;
        struct vmsbmc_transport *trans;
};

const char *get_b2p_wire_data(void);
const char *get_p2b_wire_data(void);
int hal_xport_phys_write(const char *wire_data, struct vmsbmc_message *msg);
int send_msg_on_socket(const char *sock, struct vmsbmc_message *msg);
int send_ri2c_cmd(char *ri2c_socket_path, int qcmd, char *cmd_base64, int clen,
                 char *resp, int get_resp);
int vmsbmc_queue_enqueue(struct vmsbmc_queue *queue, void *item, int items);
int vmsbmc_queue_enqueue_drop_oldest(struct vmsbmc_queue *queue, void *item,
                                     int items);
int vmsbmc_queue_isempty(struct vmsbmc_queue *queue);
int vmsbmc_queue_isfull(struct vmsbmc_queue *queue);
struct vmsbmc_queue *vmsbmc_create_queue(unsigned qid, unsigned capacity,
                                         unsigned item_sz);
struct vmsbmc_trans_priv *get_vmsbmc_trans_priv(int ctype);
vmsbmc_bool_t vmsbmc_trans_has_rx(struct vmsbmc_transport *trans,
                                  enum vmsbmc_channel_type ctype);
vmsbmc_uint32_t vmsbmc_trans_do_rx(struct vmsbmc_transport *trans,
                                   enum vmsbmc_channel_type ctype,
                                   vmsbmc_uint8_t *rx_data,
                                   vmsbmc_uint32_t max_rx_data_len);
void init_bmc_queues(void *priv);
void init_remote_i2c(void);
void *listen_socket(void* p);
int process_bmc_req(struct vmsbmc_message *msg, void *p);
void remote_i2c_resp_cb(void *opaque, int dlen, char *data);
void vmbmc_append_q_message(struct vmsbmc_trans_priv *trans_priv,
                            void *msg);
void vmsbmc_context_process_b2p_ack(struct vmsbmc_trans_priv *trans_priv);
void *vmsbmc_queue_dequeue(struct vmsbmc_queue *queue);
int vmsbmc_queue_dequeue_copy(struct vmsbmc_queue *queue, void *item,
                              vmsbmc_bool_t keep_last);

#endif // __VMSBMC_INIT_H
