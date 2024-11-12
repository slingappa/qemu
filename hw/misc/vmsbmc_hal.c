#include "qemu/osdep.h"
#include "qemu/host-utils.h"
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/main-loop.h"
#include "system/runstate.h"
#include <stdarg.h>
#include <stdio.h>
#include "vmsbmc_init.h"
#include <vmsbmc.h>
#include <vmsbmc_env.h>

__attribute__((weak)) void remote_i2c_resp_cb(void *opaque, int dlen,
                                              char *data)
{
    /* for RISCV64 its not implemented */
}

int process_bmc_req(struct vmsbmc_message *msg, void *p)
{
    remote_i2c_resp_cb(p, msg->header.dlen, (char *)msg->data);

    return 0;
}

void vmsbmc_context_process_b2p_ack(struct vmsbmc_trans_priv *trans_priv)
{
    struct vmsbmc_message *amsg = NULL;
    vmsbmc_int32_t i, bytes;
    char *rx_data = NULL;

    if (vmsbmc_queue_isempty(trans_priv->q)) {
        return;
    }

    amsg = vmsbmc_env_zalloc(trans_priv->trans->max_message_size);
    rx_data = (char *)amsg;

    /* fetch only header */
    i = 0;
    bytes = 0;
    do {
        if (vmsbmc_trans_has_rx(trans_priv->trans, trans_priv->channel_id)) {
            vmsbmc_uint8_t *byte = vmsbmc_queue_dequeue(trans_priv->q);
            *rx_data++ = *byte;
            bytes++;
            i++;
        }

        usleep(1);
    } while (bytes < sizeof(amsg->header));

    /* fetch only data */
    i = 0;
    bytes = 0;
    do {
        if (vmsbmc_trans_has_rx(trans_priv->trans,
                                trans_priv->channel_id)) {
            vmsbmc_uint8_t *byte = vmsbmc_queue_dequeue(trans_priv->q);
            *rx_data++ = *byte;
            bytes++;
        }

        usleep(1);
    } while (bytes < sizeof(amsg->header.dlen));

    process_bmc_req(amsg, trans_priv->drv_data);

    vmsbmc_env_free(amsg);
}
