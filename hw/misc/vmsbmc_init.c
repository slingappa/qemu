#include "qemu/osdep.h"
#include "qemu/log.h"
#include "qemu/host-utils.h"
#include "qemu/sockets.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <stdio.h>
#include "qapi/error.h"
#include "qemu/base64.h"
#include "qemu/timer.h"
#include "qemu/main-loop.h"
#include "qemu/main-loop.h"
#include "system/runstate.h"
#include "vmsbmc_init.h"
#include "hw/core/boards.h"
#include "libfdt.h"
#include "hw/misc/riscv_rpmi.h"
#include "hw/misc/vmsbmc/include/vmsbmc.h"
#include "hw/misc/vmsbmc/include/vmsbmc_env.h"
#include "hw/misc/vmsauth/inc/vmsauth.h"
#include "hw/misc/vmsauth/lib/inc/authinfo.h"
#include "qemu/target-info.h"
#include "qemu/error-report.h"

QemuThread bmc_stid, bmc_ptid;

#define VMSBMC_LOG_QUEUE_DEPTH 128
static struct vmsbmc_queue *vmsbmc_logging_q;

static struct vmsbmc_trans_priv *vmsbmc_trans_privs[16];

static struct vmsbmc_context_info ctx_info = {
    .build_id = { FW_BUILD_ID0, FW_BUILD_ID1, FW_BUILD_ID2, FW_BUILD_ID3 },
    .mfc_id = { MFC_MINOR, MFC_MAJOR },
    .dev_id = { DEVID_MINOR, DEVID_MAJOR },
};

static void vmsbmc_logging_queue_init(void)
{
    if (vmsbmc_logging_q) {
        return;
    }

    vmsbmc_logging_q = vmsbmc_create_queue(VMSBMC_CHANNEL_MAX,
                                           VMSBMC_LOG_QUEUE_DEPTH,
                                           sizeof(struct vmsbmc_logging_info));
}

static enum vmsbmc_error vmsbmc_logging_queue_push(
                    const struct vmsbmc_logging_info *info)
{
    if (!vmsbmc_logging_q || !info) {
        return VMSBMC_ERR_INVAL;
    }

    DPRINTF("vmsbmc_logging_queue_push: %d: %08x %08x "
            "%08x %08x %08x\n", info->tag, info->type, info->len,
            info->data[0], info->data[1], info->data[2]);
    if (vmsbmc_queue_enqueue_drop_oldest(vmsbmc_logging_q,
                                         (void *)info, 1) < 0) {
        return VMSBMC_ERR_FAILED;
    }

    return VMSBMC_SUCCESS;
}

static enum vmsbmc_error vmsbmc_logging_queue_pop(
                    struct vmsbmc_logging_info *info)
{
    if (!vmsbmc_logging_q || !info) {
        return VMSBMC_ERR_INVAL;
    }

    if (vmsbmc_queue_dequeue_copy(vmsbmc_logging_q, info, false) < 0) {
        return VMSBMC_ERR_NOTFOUND;
    }

    DPRINTF("vmsbmc_logging_queue_pop: %d: %08x %08x "
            "%08x %08x %08x\n", info->tag, info->type, info->len,
            info->data[0], info->data[1], info->data[2]);

    return VMSBMC_SUCCESS;
}


struct vmsbmc_trans_priv *get_vmsbmc_trans_priv(int ctype)
{
    return vmsbmc_trans_privs[ctype];
}

vmsbmc_bool_t vmsbmc_trans_has_rx(struct vmsbmc_transport *trans,
                                  enum vmsbmc_channel_type ctype)
{
    struct vmsbmc_trans_priv *trans_priv = trans->priv;

    return !vmsbmc_queue_isempty(trans_priv->q);
}

vmsbmc_uint32_t vmsbmc_trans_do_rx(struct vmsbmc_transport *trans,
                              enum vmsbmc_channel_type ctype,
                              vmsbmc_uint8_t *rx_data,
                              vmsbmc_uint32_t max_rx_data_len)
{
    struct vmsbmc_trans_priv *trans_priv = trans->priv;
    vmsbmc_int32_t i, bytes = 0;

    for (i = 0; i < max_rx_data_len; i++) {
        if (vmsbmc_trans_has_rx(trans, ctype)) {
            vmsbmc_uint8_t *byte = vmsbmc_queue_dequeue(trans_priv->q);
            *rx_data++ = *byte;
            bytes++;
        } else {
            return bytes;
        }
    }

    return bytes;
}

static vmsbmc_bool_t vmsbmc_trans_can_tx(struct vmsbmc_transport *trans,
                                  enum vmsbmc_channel_type ctype)
{
    if (ctype == VMSBMC_CHANNEL_B2P) {
        return true;
    } else {
        return false;
    }
}

static vmsbmc_uint32_t vmsbmc_trans_do_tx(struct vmsbmc_transport *trans,
                              enum vmsbmc_channel_type ctype,
                              vmsbmc_uint8_t *tx_data,
                              vmsbmc_uint32_t max_tx_data_len)
{
    struct vmsbmc_trans_priv *trans_priv = trans->priv;
    struct vmsbmc_message *msg = (struct vmsbmc_message *)tx_data;

    const char *wire_data = trans_priv->drv_data ?
        get_b2p_wire_data() : get_p2b_wire_data() ;

    if (tx_data) {
        hal_xport_phys_write(wire_data, msg);
        return max_tx_data_len;
    }

    return 0;
}

static enum vmsbmc_error system_request_func(void *priv,
                                      enum vmsbmc_system_request_type type)
{
    switch (type) {
    case VMSBMC_SYSTEM_GRACEFUL_SHUTDOWN:
        DPRINTF("%s: Guest graceful shutdown ...\n", __func__);
#ifdef CONFIG_RISCV_RPMI
        riscv_rpmi_inject_sysmsi(RPMI_SYS_MSI_SHUTDOWN_INDEX);
#endif
        break;
    case VMSBMC_SYSTEM_SHUTDOWN:
        DPRINTF("%s: Guest shutdown ...\n", __func__);
        qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_SHUTDOWN);
        break;
    case VMSBMC_SYSTEM_GRACEFUL_REBOOT:
        DPRINTF("%s: Guest graceful reboot ...\n", __func__);
#ifdef CONFIG_RISCV_RPMI
        riscv_rpmi_inject_sysmsi(RPMI_SYS_MSI_REBOOT_INDEX);
#endif
        break;
    case VMSBMC_SYSTEM_REBOOT:
        DPRINTF("%s: Guest reboot ...\n", __func__);
        qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
        break;
    default:
        break;
    }

    return 0;
}

static vmsbmc_uint32_t get_fw_file_version(const char *filename)
{
	uint8_t *data;
	gsize size;
	g_autoptr(GError) gerr = NULL;
	struct zstage_img_header_s *img_p;

	if (!filename) {
		return -1;
	}

	if (!g_file_get_contents(filename, (gchar **)&data, &size, &gerr)) {
		error_report("firmware file: '%s': read error %s", filename,
			     gerr->message);
		return -1;
	}

	img_p = (struct zstage_img_header_s *)(data);
	if (img_p->magic != ZSTAGE_IMG_MAGIC) {
		return 0;
	}

	return img_p->version;
}

static vmsbmc_uint32_t fw_version_func(void *priv, void *req)
{
	MachineState *ms = MACHINE(qdev_get_machine());

	if (!ms->firmware) {
		return 0;
	}

	return get_fw_file_version(ms->firmware);
}

#define TMP_FW_FILE	"/tmp/vmsbmc_fw_file.bin"
static enum vmsbmc_error fw_data_func(void *priv, void *data)
{
	struct vmsbmc_fw_message *fw_msg = (struct vmsbmc_fw_message *)data;
	MachineState *ms = MACHINE(qdev_get_machine());
	MachineClass *mc = MACHINE_CLASS(object_get_class(qdev_get_machine()));
	vmsbmc_uint32_t bytes, fd_flags;
	vmsbmc_uint32_t fw_fd;

	if (!mc->allow_rom_fw_update) {
		return VMSBMC_ERR_FAILED;
	}

	if(fw_msg->header.type != VMSBMC_FW_TYPE_ZSTAGE) {
		EPRINTF("fw data: wrong type: 0x%x \n", fw_msg->header.type);
		return VMSBMC_ERR_FAILED;
	}

	if(fw_msg->header.op != VMSBMC_FW_OP_WRITE) {
		EPRINTF("fw data: wrong operation type: 0x%x \n", fw_msg->header.op);
		return VMSBMC_ERR_FAILED;
	}

	/* Truncate temp fw if its first chunk being written */
	fd_flags = O_RDWR | O_APPEND;
	if(0 == fw_msg->header.chunk_num) {
		fd_flags |= O_CREAT | O_TRUNC;
	}

	fw_fd = open(TMP_FW_FILE, fd_flags, 0777);
	if(-1 == fw_fd) {
		error_report("fw data: %s: file open error\n", TMP_FW_FILE);
		return VMSBMC_ERR_FAILED;
	}

	bytes = write(fw_fd, &fw_msg->data, fw_msg->header.data_len);
	if(-1 == bytes) {
		error_report("fw data: %s: file write error\n", TMP_FW_FILE);
		return VMSBMC_ERR_FAILED;
	}

	close(fw_fd);

	DPRINTF("fw data: chunks: 0x%x, curr_chunk: 0x%x \n",
			fw_msg->header.total_chunks, fw_msg->header.chunk_num);

	/* Last chunk data received, authenticate the FW and commit it */
	if((fw_msg->header.total_chunks - 1)  <= fw_msg->header.chunk_num) {
		g_autoptr(GError) gerr = NULL;
		vmsbmc_uint8_t *fw_data;
		gsize size;
		vmsbmc_uint32_t status;
		vmsbmc_uint32_t ms_fw_fd, ver_cur, ver_new;
		struct zstage_img_header_s *img_p;

		/* get temp fw contents */
		if (!g_file_get_contents(TMP_FW_FILE, (gchar **)&fw_data, &size,
					 &gerr)) {
			error_report("fw data: firmware file: '%s': read error %s",
				     TMP_FW_FILE, gerr->message);
			return VMSBMC_ERR_FAILED;
		}

		/* Ensure temp fw is a zStage fw */
		img_p = (struct zstage_img_header_s *)(fw_data);
		if (img_p->magic != ZSTAGE_IMG_MAGIC) {
			error_report("fw data: Not a zStage image");
			return VMSBMC_ERR_FAILED;
		}

		/* Validate fw version */
		ver_new = img_p->version;
		ver_cur = get_fw_file_version(ms->firmware);
		if (ver_new <= ver_cur) {
			error_report("fw data: Image version error: new: %x, old: %x \n",
				     ver_new, ver_cur);
			return VMSBMC_ERR_FAILED;
		}

		/* authenticate temp fw contents */
		status = authenticate_zstage_firmware(ms, fw_data, size);
		if (status == -1) {
			error_report("fw data: Image type mismatch");
			return VMSBMC_ERR_FAILED;
		} else if (status) {
			error_report("fw data: Authentication failure");
			return VMSBMC_ERR_FAILED;
		}

		/* commit authenticated temp fw contents to the actual firmware file */
		ms_fw_fd = open(ms->firmware, O_TRUNC | O_RDWR, 0777);
		if (-1 == ms_fw_fd) {
			perror("open: ");
			return VMSBMC_ERR_FAILED;
		}

		bytes = write(ms_fw_fd, fw_data, size);
		if (-1 == bytes) {
			perror("write: ");
			return VMSBMC_ERR_FAILED;
		}

		close(ms_fw_fd);

		/* mark the commited fw for update */
		mc->update_rom_fw = true;

		/* Initiate the reset */
		qemu_system_reset_request(SHUTDOWN_CAUSE_GUEST_RESET);
	}

	return bytes;
}

static enum vmsbmc_error update_cpu_dimm_info(struct vmsbmc_context_info *info)
{
    MachineState *ms = MACHINE(qdev_get_machine());
    SysEmuTarget target = qapi_enum_parse(&SysEmuTarget_lookup, target_name(),
                                          -1, &error_abort);
    struct vmsbmc_cpu_info *cpu_info;
    struct vmsbmc_dimm_info *dimm_info;
    vmsbmc_int32_t cpu;
    const struct fdt_property *model_prop = fdt_get_property(ms->fdt, 0,
                                            "model", NULL);

    info->cpu_info = (struct vmsbmc_cpu_info *)vmsbmc_env_zalloc(
                            sizeof(struct vmsbmc_cpu_info) * ms->smp.cpus);

    /* init for all CPUs */
    for (cpu = 0; cpu < ms->smp.cpus; cpu++) {

        cpu_info = info->cpu_info;
        vmsbmc_env_memcpy(&cpu_info->arch, target_name(),
                          STR_SZ(target_name()));
        vmsbmc_env_memcpy(&cpu_info->family, model_prop->data,
                          MIN(sizeof(cpu_info->family),
                              STR_SZ(model_prop->data)));
        vmsbmc_env_memcpy(&cpu_info->socket, CPU_SOCKET, STR_SZ(CPU_SOCKET));
        vmsbmc_env_memcpy(&cpu_info->mfc, CPU_MFC, STR_SZ(CPU_MFC));
        vmsbmc_env_memcpy(&cpu_info->part_num, CPU_PARTNUM,
                          STR_SZ(CPU_PARTNUM));
        vmsbmc_env_memcpy(&cpu_info->serial_num, CPU_SERIAL,
                          STR_SZ(CPU_SERIAL));
        vmsbmc_env_memcpy(&cpu_info->proc_type, CPU_PROC_TYPE,
                          STR_SZ(CPU_PROC_TYPE));
        vmsbmc_env_memcpy(&cpu_info->instr_set, CPU_INSTR_SET,
                          STR_SZ(CPU_INSTR_SET));

        cpu_info->id = target;
        cpu_info->core_count = 1;
        cpu_info->max_threads = 1;

        cpu_info->max_speed_mhz = 3000;
        cpu_info->min_speed_mhz = 2000;
        cpu_info->cur_speed_mhz = 3000;

        cpu_info->attrs |= CPU_INFO_ATTR_64BIT_SUPP_MASK;
        cpu_info->status = CPU_INFO_STATUS_ENABLED;

        cpu_info++;
        info->num_cpus++;
    };

    /* we have single RAM DIMM*/
    info->num_dimms = 0;
    info->dimm_info = (struct vmsbmc_dimm_info *)vmsbmc_env_zalloc(
                            sizeof(struct vmsbmc_dimm_info));

    dimm_info = info->dimm_info;
    dimm_info->data_width = DIMM_DATAWIDTH;
    dimm_info->size_kb = ms->ram_size / 1024 ;
    vmsbmc_env_memcpy(&dimm_info->location, DIMM_LOCATION,
                      STR_SZ(DIMM_LOCATION));
    vmsbmc_env_memcpy(&dimm_info->type, DIMM_TYPE,
                      STR_SZ(DIMM_TYPE));
    dimm_info->max_speed_mhz = 3000;
    dimm_info->cur_speed_mhz = 3000;
    dimm_info->grp_attrs = 0;

    info->num_dimms++;

    return 0;
}

static enum vmsbmc_error update_cpu_info_func(void *priv)
{
    struct vmsbmc_context_info *info = (struct vmsbmc_context_info *)priv;

    update_cpu_dimm_info(info);

    return 0;
}

static enum vmsbmc_error update_dimm_info_func(void *priv)
{
    struct vmsbmc_context_info *info = (struct vmsbmc_context_info *)priv;

    update_cpu_dimm_info(info);

    return 0;
}

int log_count;
enum vmsbmc_error update_logging_info_cb(void *data_ptr)
{

    vmsbmc_uint32_t *data = data_ptr;
    struct vmsbmc_logging_info *latest = &ctx_info.logging_info;
    struct vmsbmc_logging_info info;

    info.len = data[1];
    if (!info.len) {
        return 0;
    }

#ifdef DEBUG
    for (int i = 0; i < (2 + data[1]); i++) {
        qemu_log_mask(LOG_GUEST_ERROR,
            "RX LOGGING: data[%d] : %x\n", i,
            ((const vmsbmc_uint32_t *)data)[i]);
    }
    qemu_log_mask(LOG_GUEST_ERROR, "\n");
#endif
    info.type = data[0];
    info.data[0] = data[2];
    info.data[1] = data[3];
    info.data[2] = data[4];
    info.tag = log_count++;

    *latest = info;

    return vmsbmc_logging_queue_push(&info);

}

static enum vmsbmc_error get_logging_info(struct vmsbmc_context_info *info,
                                          void *data_ptr)
{
    struct vmsbmc_logging_info *logging_info = data_ptr;

    if (!logging_info) {
        return VMSBMC_ERR_INVAL;
    }

    if (vmsbmc_logging_queue_pop(logging_info) == VMSBMC_SUCCESS) {
        return VMSBMC_SUCCESS;
    }

    *logging_info = info->logging_info;
    return VMSBMC_SUCCESS;
}

static enum vmsbmc_error update_logging_info(struct vmsbmc_context_info *info,
            void *data_ptr)
{
    update_logging_info_cb(data_ptr);
    return 0;
}

static enum vmsbmc_error update_logging_info_func(void *priv, void *data)
{
    struct vmsbmc_context_info *info = (struct vmsbmc_context_info *)priv;

    update_logging_info(info, data);

    return 0;
}

static enum vmsbmc_error get_logging_info_func(void *priv, void *data)
{
    struct vmsbmc_context_info *info = (struct vmsbmc_context_info *)priv;

    return get_logging_info(info, data);
}


static const struct vmsbmc_context_ops ctx_ops = {
    .system_request = &system_request_func,
    .update_cpu_info = &update_cpu_info_func,
    .update_dimm_info = &update_dimm_info_func,
    .update_logging_info = &update_logging_info_func,
    .get_logging_info = &get_logging_info_func,
    .fw_data = &fw_data_func,
    .fw_version = &fw_version_func,
};

static const struct vmsbmc_transport_ops trans_ops = {
    .has_rx = &vmsbmc_trans_has_rx,
    .do_rx = &vmsbmc_trans_do_rx,
    .can_tx = &vmsbmc_trans_can_tx,
    .do_tx = &vmsbmc_trans_do_tx,
};

static struct vmsbmc_context *create_context(
                                    struct vmsbmc_trans_priv *trans_priv)
{
    struct vmsbmc_transport *trans;
    struct vmsbmc_context *ctx;

    trans = vmsbmc_transport_simple_create("vmsbmc_transport", false,
                                           VMSBMC_MAX_MSG_SIZE, &trans_ops,
                                           trans_priv);
    if (!trans) {
        EPRINTF("Transport creation failed\n");
        return NULL;
    }

    ctx = vmsbmc_context_create("vmsbmc_context", trans, &ctx_info, &ctx_ops,
                                &ctx_info);
    if (!ctx) {
        EPRINTF("Context creation failed\n");
        return NULL;
    }

    trans_priv->ctx = ctx;
    trans_priv->trans = trans;

    return ctx;
}

static void *process_ri2c_bmc_queues(void *p)
{
    struct vmsbmc_trans_priv *trans_priv = p;

    while (1) {
        vmsbmc_context_process_b2p_ack(trans_priv);
        usleep(1);
    }

    return NULL;
}

void init_bmc_queues(void *priv)
{
    struct vmsbmc_context *ctx;
    struct vmsbmc_trans_priv *trans_priv;

    vmsbmc_logging_queue_init();

    trans_priv = vmsbmc_env_zalloc(sizeof(*trans_priv));
    if (!trans_priv) {
        EPRINTF("Context priv create failed\n");
        return;
    }

    trans_priv->channel_id = VMSBMC_CHANNEL_P2B;
    trans_priv->q = vmsbmc_create_queue(VMSBMC_CHANNEL_P2B, VMSBMC_QUEUE_SIZE,
                                        sizeof(char));
    if (!trans_priv->q) {
        EPRINTF("Context priv queue create failed\n");
        return;
    }

    vmsbmc_trans_privs[VMSBMC_CHANNEL_P2B] = trans_priv;

    trans_priv->b2p_wire_data = get_b2p_wire_data();
    trans_priv->p2b_wire_data = get_p2b_wire_data();
    trans_priv->drv_data = priv;

    ctx = create_context(trans_priv);
    if (!ctx) {
        EPRINTF("Context created failed\n");
        return;
    }

    /* setup socket backends */
    qemu_thread_create(&bmc_stid, "bmc_listen_socket", listen_socket,
                       (void *)trans_priv,
                       QEMU_THREAD_DETACHED);

    /* start queue processors  */
    qemu_thread_create(&bmc_ptid, "bmc_process_ri2c_queues",
                       process_ri2c_bmc_queues, trans_priv,
                       QEMU_THREAD_DETACHED);

    return;
}

static void *process_puc_queues(void *p)
{
    struct vmsbmc_trans_priv *trans_priv = p;
    struct vmsbmc_context *ctx = trans_priv->ctx;

    while (1) {
        vmsbmc_context_process_b2p_request(ctx);
        usleep(1);
    }

    return NULL;
}

void init_remote_i2c(void)
{
    struct vmsbmc_context *ctx;
    struct vmsbmc_trans_priv *trans_priv;

    vmsbmc_logging_queue_init();

    trans_priv = vmsbmc_env_zalloc(sizeof(*trans_priv));
    if (!trans_priv) {
        EPRINTF("Context priv create failed\n");
        return;
    }

    trans_priv->channel_id = VMSBMC_CHANNEL_B2P;
    trans_priv->q = vmsbmc_create_queue(VMSBMC_CHANNEL_B2P, VMSBMC_QUEUE_SIZE,
                                        sizeof(char));
    if (!trans_priv->q) {
        EPRINTF("Context priv queue create failed\n");
        return;
    }

    vmsbmc_trans_privs[VMSBMC_CHANNEL_B2P] = trans_priv;

    trans_priv->b2p_wire_data = get_b2p_wire_data();
    trans_priv->p2b_wire_data = get_p2b_wire_data();
    trans_priv->drv_data = NULL;

    update_cpu_dimm_info(&ctx_info);

    ctx = create_context(trans_priv);
    if (!ctx) {
        EPRINTF("Context create failed\n");
        return;
    }

    /* setup socket backends */
    qemu_thread_create(&bmc_stid, "puc_listen_socket", listen_socket,
                       (void *)trans_priv,
                       QEMU_THREAD_DETACHED);

    /* start queue processors  */
    qemu_thread_create(&bmc_ptid, "puc_process_ri2c_queues",
                       process_puc_queues, trans_priv,
                       QEMU_THREAD_DETACHED);

}
