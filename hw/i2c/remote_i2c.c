/*
 *  Remote I2C slave Emulation
 *
 * Copyright (c) 2024 Ventana Micro Systems, Inc.
 *
 * Author: Subrahmanya Lingappa <slingappa@ventanamicro.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 or
 * (at your option) any later version.
 */

#include "qemu/osdep.h"
#include "qemu/main-loop.h"
#include "hw/i2c/i2c.h"
#include "qemu/log.h"
#include "hw/core/qdev-properties.h"
#include <sys/mman.h>
#include "trace.h"

//#define DEBUG 1
#ifdef DEBUG
#define DPRINTF         printf
#else
#define DPRINTF(msg...)
#endif

#define TYPE_REMOTE_I2C "remote-i2c"
OBJECT_DECLARE_SIMPLE_TYPE(RemoteI2CState, REMOTE_I2C);

int send_msg_on_socket(const char *sock, void *msg);
void init_bmc_queues(void *p);
void remote_i2c_resp_cb(void *opaque, int dlen, char *data);

#define MAX_RX_BUF_SZ		(4 * 1024)
#define MAX_RESULT_BUF_SZ	1024
#define MAX_RESULT_BUF_OFFSET	(MAX_RX_BUF_SZ - MAX_RESULT_BUF_SZ)
struct RemoteI2CState {
    I2CSlave parent_obj;
    I2CBus *bus;
    QEMUBH *bh;
    int curr_op;
    int rx_len;
    int rx_pos;
    uint8_t rx_buf[MAX_RX_BUF_SZ];
    int tx_len;
    int tx_pos;
    uint8_t tx_buf[MAX_RX_BUF_SZ];
    char *tsocket;
    int node_id;
};

enum op_s {
    OP_RD = 1,
    OP_WR = 2,
};

void remote_i2c_resp_cb(void *opaque, int dlen, char *data)
{
    RemoteI2CState *s = opaque;
    I2CSlave *i2c = I2C_SLAVE(s);

    trace_remote_i2c_resp(i2c->address, dlen);
#ifdef DEBUG
    DPRINTF(" remote_i2c_resp_cb: dlen: %d \n", dlen);
    for (int i = 0; i < dlen; i++)
	    DPRINTF("%d: 0x02%x ", i+ MAX_RESULT_BUF_OFFSET, data[i]);
    DPRINTF("\n");
#endif

    memcpy((char *)s->rx_buf +  MAX_RESULT_BUF_OFFSET, data, dlen);
}
char zeroes[MAX_RESULT_BUF_SZ];

static void remote_i2c_bh(void *opaque)
{
    RemoteI2CState *s = opaque;
    I2CSlave *i2c = I2C_SLAVE(s);

    trace_remote_i2c_bh(i2c->address, s->rx_pos);

	/* Clear the result data */
    memset((char *)s->rx_buf + MAX_RESULT_BUF_OFFSET, 0, MAX_RESULT_BUF_SZ);
	/* Send the request data */
    send_msg_on_socket(s->tsocket, (char *)&s->tx_buf);
	/* Clear the request data after processing */
    //memset((char *)s->rx_buf, 0, MAX_RESULT_BUF_OFFSET);
}

static void remote_i2c_realize(DeviceState *dev, Error **errp)
{
    RemoteI2CState *s = REMOTE_I2C(dev);

    s->bus = I2C_BUS(qdev_get_parent_bus(dev));
    s->bh = qemu_bh_new(remote_i2c_bh, s);
    s->rx_len = 0;
    s->rx_pos = 0;
    memset(s->rx_buf, 0, sizeof(s->rx_buf));

    init_bmc_queues(s);
}

static int remote_i2c_event(I2CSlave *i2c, enum i2c_event event)
{
    RemoteI2CState *s = REMOTE_I2C(i2c);

    trace_remote_i2c_event(event);

    switch (event) {

    case I2C_START_RECV:
        s->curr_op = OP_RD;
        break;

    case I2C_START_SEND:
        s->curr_op = OP_WR;
        trace_remote_i2c_rx_start(i2c->address);

        s->rx_pos = -1;
        s->rx_len = 0;
        break;

    case I2C_START_SEND_ASYNC:
        break;

    case I2C_FINISH:
        if (s->curr_op == OP_WR) {
            /* Validate buffer bounds before copying */
            if (s->rx_len > 0 && s->rx_pos >= s->rx_len &&
                (s->rx_pos - s->rx_len) < MAX_RX_BUF_SZ &&
                s->rx_len <= MAX_RX_BUF_SZ) {

                memset(s->tx_buf, 0, sizeof(s->tx_buf));
		        memcpy(s->tx_buf,  (char *)&s->rx_buf[s->rx_pos - s->rx_len], s->rx_len);

                s->tx_pos = s->rx_pos;
                s->tx_len = s->rx_len;
#ifdef DEBUG
                DPRINTF("Copied %d bytes to tx_buf: ", s->rx_len);
                for (int i = 0; i < s->rx_len && i < 32; i++) {
                    DPRINTF("%02x ", s->tx_buf[i]);
                }
                DPRINTF("\n");
#endif
                /* process data */
                qemu_bh_schedule(s->bh);
            } else {
                DPRINTF("ERROR: %s:%d: Invalid buffer state - rx_pos: %d, rx_len: %d\n",
                       __func__, __LINE__, s->rx_pos, s->rx_len);
            }
        }

        trace_remote_i2c_rx_end(i2c->address);
        break;

    case I2C_NACK:
        break;

    }
    return 0;
}

static uint8_t remote_i2c_recv(I2CSlave *i2c)
{
    char data;
    RemoteI2CState *s = REMOTE_I2C(i2c);

    /* rx_pos is only the offset from result base, so add it */
    int pos = MAX_RESULT_BUF_OFFSET + s->rx_pos;

    assert(pos < sizeof(s->rx_buf));
    data = s->rx_buf[pos];
    trace_remote_i2c_tx_data(i2c->address, pos , data);
    s->rx_pos++;

    return data;

}

static int remote_i2c_send(I2CSlave *i2c, uint8_t data)
{
    RemoteI2CState *s = REMOTE_I2C(i2c);

    if (s->rx_pos == -1) {
        s->rx_pos = data;
    } else {
        s->rx_buf[s->rx_pos++] = data;
        s->rx_len++;
        trace_remote_i2c_rx_data(i2c->address, (s->rx_pos - 1), data);
    }

    return 0;
}

static const Property remote_i2c_props[] = {
     DEFINE_PROP_INT32("node_id", RemoteI2CState, node_id, 0x00),
     DEFINE_PROP_STRING("tsocket", RemoteI2CState, tsocket),
};

static void remote_i2c_class_init(ObjectClass *oc, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(oc);
    I2CSlaveClass *i2c = I2C_SLAVE_CLASS(oc);

    device_class_set_props(dc, remote_i2c_props);
    dc->realize = remote_i2c_realize;
    i2c->event = remote_i2c_event;
    i2c->recv = remote_i2c_recv;
    i2c->send = remote_i2c_send;

}

static const TypeInfo remote_i2c_types[] = {
    {
        .name = TYPE_REMOTE_I2C,
        .parent = TYPE_I2C_SLAVE,
        .instance_size = sizeof(RemoteI2CState),
        .class_init = remote_i2c_class_init,
    },
};

DEFINE_TYPES(remote_i2c_types);
