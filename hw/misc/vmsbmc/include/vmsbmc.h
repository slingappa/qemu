/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2024 Ventana Micro Systems Inc.
 */

#ifndef __VMSBMC_H__
#define __VMSBMC_H__

#include <vmsbmc_env.h>

/** VMSBMC Message Header */
struct vmsbmc_message_header {
	vmsbmc_uint16_t id;
	vmsbmc_uint16_t tag;
	vmsbmc_uint16_t resv;
	vmsbmc_uint16_t dlen;
};

/** VMSBMC Message */
struct vmsbmc_message {
	struct vmsbmc_message_header header;
	vmsbmc_uint8_t data[0];
};

/** VMSBMC Error Types */
enum vmsbmc_error {
	/* Success */
	VMSBMC_SUCCESS =  0,
	/* General fail */
	VMSBMC_ERR_FAILED = -1,
	/* Service/feature not supported */
	VMSBMC_ERR_NOTSUPP = -2,
	/* Invalid Parameter  */
	VMSBMC_ERR_INVAL = -3,
	/* Insufficient permissions  */
	VMSBMC_ERR_DENIED = -4,
	/* Requested resource not found */
	VMSBMC_ERR_NOTFOUND = -5,
	/* Requested resource out of range */
	VMSBMC_ERR_OUTOFRANGE = -6,
	/* Resource limit reached */
	VMSBMC_ERR_OUTOFRES = -7,
	/* Operation failed due to hardware issues  */
	VMSBMC_ERR_HWFAULT  = -8,
	/* System currently busy, retry later */
	VMSBMC_ERR_BUSY = -9,
	/* Operation timed out*/
	VMSBMC_ERR_TIMEOUT = -10,
	/* Error in communication, retry later */
	VMSBMC_ERR_COMMS = -11,
	/*
	 * Operation failed as it was already in progress or the state has
	 * changed already for which the operation was carried out.
	 */
	VMSBMC_ERR_ALREADY  = -12,
	/* Error in implementation which violates the specification version */
	VMSBMC_ERR_IMPL = -13,
	VMSBMC_ERR_RESERVED_START = -14,
	VMSBMC_ERR_RESERVED_END = -127,
	VMSBMC_ERR_VENDOR_START = -128,
};

/** VMSBMC Channel Types */
enum vmsbmc_channel_type {
	/* BMC to PuC Channel */
	VMSBMC_CHANNEL_B2P = 0,
	/* PuC to BMC Channel */
	VMSBMC_CHANNEL_P2B,
	VMSBMC_CHANNEL_MAX,
};

/**
 * \defgroup VMSBMC_TRANSPORT_INTERFACE VMSBMC Transport Library Interface
 * @brief Global functions and data structures implemented by the VMSBMC library
 * for managing VMSBMC transport.
 * @{
 */

struct vmsbmc_transport;

/**
 * Implementation specific VMSBMC transport operations
 *
 * @brief Structure representing a VMSBMC transport operations.
 */
struct vmsbmc_transport_ops {
	/**
	 * Callback to check if a VMSBMC channel has receive data
	 *
	 * Note: This function must be called with transport lock held.
	 */
	vmsbmc_bool_t (*has_rx)(struct vmsbmc_transport *trans,
				enum vmsbmc_channel_type ctype);

	/**
	 * Callback to check if a VMSBMC channel can transmit data
	 *
	 * Note: This function must be called with transport lock held.
	 */
	vmsbmc_bool_t (*can_tx)(struct vmsbmc_transport *trans,
				enum vmsbmc_channel_type ctype);

	/**
	 * Callback to receive data
	 *
	 * Note: This function must be called with transport lock held.
	 */
	vmsbmc_uint32_t (*do_rx)(struct vmsbmc_transport *trans,
				 enum vmsbmc_channel_type ctype,
				 vmsbmc_uint8_t *rx_data,
				 vmsbmc_uint32_t max_rx_data_len);

	/**
	 * Callback to transmit data
	 *
	 * Note: This function must be called with transport lock held.
	 */
	vmsbmc_uint32_t (*do_tx)(struct vmsbmc_transport *trans,
				 enum vmsbmc_channel_type ctype,
				 vmsbmc_uint8_t *tx_data,
				 vmsbmc_uint32_t tx_data_len);
};

/**
 * VMSBMC transport instance
 *
 * @brief Structure representing a VMSBMC transport between the platform
 * firmware and remote BMC.
 */
struct vmsbmc_transport {
	/** Name of the transport */
	const char *name;

	/** Endianness of the messages transferred through this transport */
	vmsbmc_bool_t is_be;

	/** Max message size in transport channels */
	vmsbmc_uint16_t max_message_size;

	/** Implementation specific operations */
	const struct vmsbmc_transport_ops *ops;

	/** Lock to synchronize transport access (optional) */
	void *lock;

	/** Private data of the transport implementation */
	void *priv;
};

/**
 * @brief Check if a specified VMSBMC channel type has received (Rx) message
 *
 * @param[in] ctx pointer to VMSBMC context instance
 * @param[in] ctype type of the VMSBMC channel
 * @return true if Rx message available and false if not available
 */
vmsbmc_bool_t vmsbmc_transport_has_rx(struct vmsbmc_transport *trans,
				      enum vmsbmc_channel_type ctype);

/**
 * @brief Check if a specified VMSBMC channel type can transmit (Tx) message
 *
 * @param[in] ctx pointer to VMSBMC context instance
 * @param[in] ctype type of the VMSBMC channel
 * @return true if Tx message can be transmitted and false if cannot be transmitted
 */
vmsbmc_bool_t vmsbmc_transport_can_tx(struct vmsbmc_transport *trans,
				      enum vmsbmc_channel_type ctype);

/**
 * @brief Receive a VMSBMC message to a specified VMSBMC channel type
 *
 * @param[in] trans		pointer to VMSBMC transport instance
 * @param[in] ctype		type of the VMSBMC channel
 * @param[in] rx_msg		pointer to the received VMSBMC message
 * @return enum vmsbmc_error
 */
enum vmsbmc_error vmsbmc_transport_rx_message(struct vmsbmc_transport *trans,
					      enum vmsbmc_channel_type ctype,
					      struct vmsbmc_message *rx_msg);

/**
 * @brief Transmit a VMSBMC message to a specified VMSBMC channel type
 *
 * @param[in] trans		pointer to VMSBMC transport instance
 * @param[in] ctype		type of the VMSBMC channel
 * @param[in] tx_msg		pointer to the VMSBMC message to be transmitted
 * @return enum vmsbmc_error
 */
enum vmsbmc_error vmsbmc_transport_tx_message(struct vmsbmc_transport *trans,
					      enum vmsbmc_channel_type ctype,
					      struct vmsbmc_message *tx_msg);

/**
 * @brief Create a simple VMSBMC transport instance
 *
 * @param[in] name		name of the context instance
 * @param[in] is_be		transport is big-endian
 * @param[in] max_message_size	maximum message size
 * @param[in] ops		pointer to implementation specific operations
 * @param[in] ops_priv		pointer to private data of implementation specific operations
 * @return pointer to VMSBMC context upon success and NULL upon failure
 */
struct vmsbmc_transport *vmsbmc_transport_simple_create(const char *name,
							vmsbmc_bool_t is_be,
							vmsbmc_uint16_t max_message_size,
							const struct vmsbmc_transport_ops *ops,
							void *ops_priv);

/**
 * @brief Destroy (of free) a VMSBMC transport instance
 *
 * @param[in] trans		pointer to VMSBMC transport instance
 */
void vmsbmc_transport_simple_destroy(struct vmsbmc_transport *trans);

/** @} */

/*****************************************************************************/

/**
 * \defgroup VMSBMC_CONTEXT_INTERFACE VMSBMC Context Library Interface
 * @brief Global functions and data structures implemented by the VMSBMC library
 * for managing VMSBMC context.
 * @{
 */

/**
 * @brief Opaque VMSBMC execution context which groups together a VMSBMC transport
 * instance and library internals.
 */
struct vmsbmc_context;

/** VMSBMC system request types */
enum vmsbmc_system_request_type {
	VMSBMC_SYSTEM_SHUTDOWN = 0,
	VMSBMC_SYSTEM_GRACEFUL_SHUTDOWN,
	VMSBMC_SYSTEM_REBOOT,
	VMSBMC_SYSTEM_GRACEFUL_REBOOT,
};

/** Implementation specific VMSBMC context operations */
struct vmsbmc_context_ops {
	/** Handle system request (mandatory) */
	enum vmsbmc_error (*system_request)(void *priv,
					enum vmsbmc_system_request_type type);
	/** update the latest host CPU info in the vmsbmc_context_info */
	enum vmsbmc_error (*update_cpu_info)(void *priv);
	/** update the latest host DIMM info in the vmsbmc_context_info */
	enum vmsbmc_error (*update_dimm_info)(void *priv);
    /** update the latest host LOGGING info in the vmsbmc_context_info */
    enum vmsbmc_error (*update_logging_info)(void *priv, void *data);
    /** get the next host LOGGING info entry */
    enum vmsbmc_error (*get_logging_info)(void *priv, void *data);
	/** handle the fw_data */
	enum vmsbmc_error (*fw_data)(void *priv, void *data);
	/** handle the fw_version */
	vmsbmc_uint32_t (*fw_version)(void *priv, void *data);
};

/** VMSBMC host cpu info */
struct vmsbmc_cpu_info {
	/** Socket name */
	vmsbmc_uint8_t socket[16];
	/** Family name */
	vmsbmc_uint8_t family[32];
	/** Architecture name */
	vmsbmc_uint8_t arch[16];
	/** Manufacturer name */
	vmsbmc_uint8_t mfc[16];
	/** Part number */
	vmsbmc_uint8_t part_num[16];
	/** Serial number */
	vmsbmc_uint8_t serial_num[16];
	/** Processor type, eg: CPU, FPGA, ..  */
	vmsbmc_uint8_t proc_type[16];
	/** Instruction set type, eg: ARM-A64, RISC-64 ..  */
	vmsbmc_uint8_t instr_set[16];
	/** ID As per DMTF DSP0134 Section 7.5.3 */
	vmsbmc_uint64_t id;
	/** Max speed in Mhz  */
	vmsbmc_uint32_t max_speed_mhz;
	/** Min speed in Mhz  */
	vmsbmc_uint32_t min_speed_mhz;
	/** Configured speed in Mhz  */
	vmsbmc_uint32_t cur_speed_mhz;
	/** Core count  */
	vmsbmc_uint16_t core_count;
	/** Thread count  */
	vmsbmc_uint16_t max_threads;
	/** flag if 64 bit is supported  */
#define CPU_INFO_ATTR_64BIT_SUPP_POS 0
#define CPU_INFO_ATTR_64BIT_SUPP_MASK (1 << CPU_INFO_ATTR_64BIT_SUPP_POS)
	/** flag if multicores supported  */
#define CPU_INFO_ATTR_MULTICORE_SUPP_POS 1
#define CPU_INFO_ATTR_MULTICORE_SUPP_MASK (1 << CPU_INFO_ATTR_MULTICORE_SUPP_POS)
	/** flag if hardware threads supported  */
#define CPU_INFO_ATTR_HWTHRDS_SUPP_POS 2
#define CPU_INFO_ATTR_HWTHRDS_SUPP_MASK (1 << CPU_INFO_ATTR_HWTHRDS_SUPP_POS)
	/** flag if execution protection is supported  */
#define CPU_INFO_ATTR_EXEC_PROT_SUPP_POS 0
#define CPU_INFO_ATTR_EXEC_PROT_SUPP_MASK (1 << CPU_INFO_ATTR_EXEC_PROT_SUPP_POS)
	/** flag if enhanced virtualization is supported  */
#define CPU_INFO_ATTR_EVIRT_SUPP_POS 0
#define CPU_INFO_ATTR_EVIRT_SUPP_MASK (1 << CPU_INFO_ATTR_EVIRT_SUPP_POS)
	/** flag if power and perforrmance control supported  */
#define CPU_INFO_ATTR_PPCTRL_SUPP_POS 0
#define CPU_INFO_ATTR_PPCTRL_SUPP_MASK (1 << CPU_INFO_ATTR_PPCTRL_SUPP_POS)
	/** attribute bitmap with flags defined above  */
	vmsbmc_uint64_t attrs;
	/** flag if CPU is enabled  */
#define CPU_INFO_STATUS_ENABLED 1
	vmsbmc_uint8_t status;
};

/** VMSBMC host memory DIMM info */
struct vmsbmc_dimm_info {
	/** data width */
	vmsbmc_uint16_t data_width;
	/** size in KB */
	vmsbmc_uint64_t size_kb;
	/** location string, Socket on base board where Memory located,for example CPU1_DIMM_B1 */
	vmsbmc_uint8_t location[16];
	/** type string, defined by SMBIOS. eg: RAM, DRAM, SRAM, ...*/
	vmsbmc_uint8_t type[16];
	/** Max speed in Mhz  */
	vmsbmc_uint32_t max_speed_mhz;
	/** Configured speed in Mhz  */
	vmsbmc_uint32_t cur_speed_mhz;
	/** Group attributes */
	vmsbmc_uint8_t grp_attrs;
};

/** VMSBMC logging info */
struct vmsbmc_logging_info {
   /** status  */
   vmsbmc_uint32_t type;
   vmsbmc_uint32_t len;
   vmsbmc_uint32_t data[3];
   vmsbmc_uint32_t tag;
};

/** VMSBMC context info, Implementation specific info */
struct vmsbmc_context_info {
	vmsbmc_uint8_t build_id[4];
	vmsbmc_uint8_t mfc_id[2];
	vmsbmc_uint8_t dev_id[2];
	vmsbmc_uint32_t num_cpus;
	struct vmsbmc_cpu_info *cpu_info;
	vmsbmc_uint32_t num_dimms;
	struct vmsbmc_dimm_info *dimm_info;
    struct vmsbmc_logging_info logging_info;
};

/** VMSBMC FW Types */
enum vmsbmc_fw_type {
	/* Zstage */
	VMSBMC_FW_TYPE_ZSTAGE =  0,
	VMSBMC_FW_TYPE_MAX
};

/** VMSBMC FW Op types */
enum vmsbmc_fw_op {
	VMSBMC_FW_OP_READ =  0,
	VMSBMC_FW_OP_WRITE = 1,
	VMSBMC_FW_OP_MAX
};

/** VMSBMC FW Message Header */
struct vmsbmc_fw_header {
	vmsbmc_uint16_t type;
	vmsbmc_uint16_t op;
	vmsbmc_uint32_t chunk_num;
	vmsbmc_uint32_t total_chunks;
	vmsbmc_uint16_t resv;
	vmsbmc_uint16_t data_len;
};

/** VMSBMC FW Message */
struct vmsbmc_fw_message {
	struct vmsbmc_fw_header header;
	vmsbmc_uint8_t data[];
};

/**
 * @brief Process requests from application processors for a VMSBMC context
 *
 * @param[in] cntx		pointer to the VMSBMC context
 */
void vmsbmc_context_process_b2p_request(struct vmsbmc_context *cntx);

/**
 * @brief Create a VMSBMC context instance
 *
 * @param[in] name		name of the context instance
 * @param[in] trans		pointer to VMSBMC transport instance
 * @param[in] info		pointer to implementation specific info
 * @param[in] ops		pointer to implementation specific operations
 * @param[in] ops_priv		pointer to private data of implementation specific operations
 * @return pointer to VMSBMC context upon success and NULL upon failure
 */
struct vmsbmc_context *vmsbmc_context_create(const char *name,
					     struct vmsbmc_transport *trans,
					     struct vmsbmc_context_info *info,
					     const struct vmsbmc_context_ops *ops,
					     void *ops_priv);

/**
 * @brief Destroy (of free) a VMSBMC context instance
 *
 * @param[in] cntx		pointer to VMSBMC context instance
 */
void vmsbmc_context_destroy(struct vmsbmc_context *cntx);

/** @} */

#endif /* __VMSBMC_H__ */
