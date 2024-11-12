/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems Inc.
 */

#include <vmsbmc.h>

#undef DEBUG

#ifdef DEBUG
#define DPRINTF(msg...)		vmsbmc_env_printf(msg)
#else
#define DPRINTF(msg...)
#endif

static inline vmsbmc_bool_t __vmsbmc_transport_has_rx(struct vmsbmc_transport *trans,
						      enum vmsbmc_channel_type ctype)
{
	const struct vmsbmc_transport_ops *ops = trans->ops;

	return (ops && ops->has_rx) ? ops->has_rx(trans, ctype) : true;
}

vmsbmc_bool_t vmsbmc_transport_has_rx(struct vmsbmc_transport *trans,
				      enum vmsbmc_channel_type ctype)
{
	vmsbmc_bool_t ret;

	if (!trans) {
		DPRINTF("%s: NULL transport pointer\n", __func__);
		return false;
	}

	if (ctype >= VMSBMC_CHANNEL_MAX) {
		DPRINTF("%s: %s: invalid ctype %d\n", __func__, trans->name, ctype);
		return false;
	}

	vmsbmc_env_lock(trans->lock);
	ret = __vmsbmc_transport_has_rx(trans, ctype);
	vmsbmc_env_unlock(trans->lock);

	return ret;
}

static inline vmsbmc_bool_t __vmsbmc_transport_can_tx(struct vmsbmc_transport *trans,
						      enum vmsbmc_channel_type ctype)
{
	const struct vmsbmc_transport_ops *ops = trans->ops;

	return (ops && ops->can_tx) ? ops->can_tx(trans, ctype) : false;
}

vmsbmc_bool_t vmsbmc_transport_can_tx(struct vmsbmc_transport *trans,
				      enum vmsbmc_channel_type ctype)
{
	vmsbmc_bool_t ret;

	if (!trans) {
		DPRINTF("%s: NULL transport pointer\n", __func__);
		return true;
	}

	if (ctype >= VMSBMC_CHANNEL_MAX) {
		DPRINTF("%s: %s: invalid ctype %d\n", __func__, trans->name, ctype);
		return true;
	}

	vmsbmc_env_lock(trans->lock);
	ret = __vmsbmc_transport_can_tx(trans, ctype);
	vmsbmc_env_unlock(trans->lock);

	return ret;
}

enum vmsbmc_error vmsbmc_transport_rx_message(struct vmsbmc_transport *trans,
					      enum vmsbmc_channel_type ctype,
					      struct vmsbmc_message *rx_msg)
{
	const struct vmsbmc_transport_ops *ops;
	struct vmsbmc_message_header *mhdr;
	vmsbmc_uint32_t rx_data_len, recv;
	vmsbmc_uint8_t *rx_data;

	if (!trans || !rx_msg) {
		DPRINTF("%s: NULL transport or message pointer\n", __func__);
		return VMSBMC_ERR_INVAL;
	}

	if (ctype >= VMSBMC_CHANNEL_MAX) {
		DPRINTF("%s: %s: invalid ctype %d\n", __func__, trans->name, ctype);
		return VMSBMC_ERR_INVAL;
	}

	ops = trans->ops;
	if (!ops || !ops->has_rx || !ops->do_rx) {
		DPRINTF("%s: %s: receive operation not supported for ctype %d\n",
			__func__, trans->name, ctype);
		return VMSBMC_ERR_NOTSUPP;
	}

	vmsbmc_env_lock(trans->lock);

	rx_data = (void *)rx_msg;

	rx_data_len = sizeof(rx_msg->header);
	while (rx_data_len) {
		if (!__vmsbmc_transport_has_rx(trans, ctype)) {
			continue;
		}

		recv = ops->do_rx(trans, ctype, rx_data, rx_data_len);
		rx_data_len -= recv;
		rx_data += recv;
	}

	mhdr = &rx_msg->header;
	mhdr->id = vmsbmc_to_xe16(trans->is_be, mhdr->id);
	mhdr->tag = vmsbmc_to_xe16(trans->is_be, mhdr->tag);
	mhdr->resv = vmsbmc_to_xe16(trans->is_be, mhdr->resv);
	mhdr->dlen = vmsbmc_to_xe16(trans->is_be, mhdr->dlen);

	rx_data_len = mhdr->dlen;
	while (rx_data_len) {
		if (!__vmsbmc_transport_has_rx(trans, ctype)) {
			DPRINTF("%s: %s: ctype %d cannot Rx\n",
				__func__, trans->name, ctype);
			continue;
		}

		recv = ops->do_rx(trans, ctype, rx_data, rx_data_len);
		rx_data_len -= recv;
		rx_data += recv;
	}

	vmsbmc_env_unlock(trans->lock);

	return VMSBMC_SUCCESS;
}

enum vmsbmc_error vmsbmc_transport_tx_message(struct vmsbmc_transport *trans,
					      enum vmsbmc_channel_type ctype,
					      struct vmsbmc_message *tx_msg)
{
	const struct vmsbmc_transport_ops *ops;
	struct vmsbmc_message_header *mhdr;
	vmsbmc_uint32_t tx_data_len, sent;
	vmsbmc_uint8_t *tx_data;

	if (!trans || !tx_msg) {
		DPRINTF("%s: NULL transport or message pointer\n", __func__);
		return VMSBMC_ERR_INVAL;
	}

	if (ctype >= VMSBMC_CHANNEL_MAX) {
		DPRINTF("%s: %s: invalid ctype %d\n", __func__, trans->name, ctype);
		return VMSBMC_ERR_INVAL;
	}

	ops = trans->ops;
	if (!ops || !ops->can_tx || !ops->do_tx) {
		DPRINTF("%s: %s: transmit operation not supported for ctype %d\n",
			__func__, trans->name, ctype);
		return VMSBMC_ERR_NOTSUPP;
	}

	/* Get the Tx data pointer and Tx data len */
	tx_data = (void *)tx_msg;
	tx_data_len = sizeof(tx_msg->header) + tx_msg->header.dlen;

	/* Convert header fields to match transport endianness */
	mhdr = &tx_msg->header;
	mhdr->id = vmsbmc_to_xe16(trans->is_be, mhdr->id);
	mhdr->tag = vmsbmc_to_xe16(trans->is_be, mhdr->tag);
	mhdr->resv = vmsbmc_to_xe16(trans->is_be, mhdr->resv);
	mhdr->dlen = vmsbmc_to_xe16(trans->is_be, mhdr->dlen);

	/* Receive the message */
	vmsbmc_env_lock(trans->lock);
	while (tx_data_len) {
		if (!__vmsbmc_transport_can_tx(trans, ctype)) {
			DPRINTF("%s: %s: ctype %d cannot Tx\n",
				__func__, trans->name, ctype);
			continue;
		}

		sent = ops->do_tx(trans, ctype, tx_data, tx_data_len);
		tx_data_len -= sent;
		tx_data += sent;
	}
	vmsbmc_env_unlock(trans->lock);

	/* Reverse the endian conversion of header fields */
	mhdr->id = vmsbmc_to_xe16(trans->is_be, mhdr->id);
	mhdr->tag = vmsbmc_to_xe16(trans->is_be, mhdr->tag);
	mhdr->resv = vmsbmc_to_xe16(trans->is_be, mhdr->resv);
	mhdr->dlen = vmsbmc_to_xe16(trans->is_be, mhdr->dlen);

	return VMSBMC_SUCCESS;
}

struct vmsbmc_transport *vmsbmc_transport_simple_create(const char *name,
							vmsbmc_bool_t is_be,
							vmsbmc_uint16_t max_message_size,
							const struct vmsbmc_transport_ops *ops,
							void *ops_priv)
{
	struct vmsbmc_transport *trans;

	if (!name || !max_message_size || !ops) {
		DPRINTF("%s: invalid parameters\n", __func__);
		return NULL;
	}

	trans = vmsbmc_env_zalloc(sizeof(*trans));
	if (!trans) {
		DPRINTF("%s: %s: transport allocation failed\n", __func__, name);
		return NULL;
	}

	trans->name = name;
	trans->is_be = is_be;
	trans->max_message_size = max_message_size;
	trans->ops = ops;
	trans->lock = vmsbmc_env_alloc_lock();
	trans->priv = ops_priv;

	return trans;
}

void vmsbmc_transport_simple_destroy(struct vmsbmc_transport *trans)
{
	if (!trans)
		return;

	vmsbmc_env_free_lock(trans->lock);
	vmsbmc_env_free(trans);
}
