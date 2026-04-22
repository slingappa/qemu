#include "librpmi.h"

int add_logging_group(void *rctx);
void rpmi_do_set_logging(void *priv, void *data, rpmi_uint8_t is_be);

#ifdef CONFIG_VMS_BMC
extern void update_logging_info_cb(void *data);

void rpmi_do_set_logging(void *priv, void *data, rpmi_uint8_t is_be)
{
    update_logging_info_cb(data);
}
#else
void rpmi_do_set_logging(void *priv, void *data, rpmi_uint8_t is_be)
{
    return;
}
#endif

struct rpmi_logging_platform_ops rpmi_logging_ops = {
    .do_set_logging = rpmi_do_set_logging
};

int add_logging_group(void *rctx)
{
    struct rpmi_service_group *grp;

    grp = rpmi_service_group_logging_create(&rpmi_logging_ops, rctx);

    if (!grp) {
        return -1;
    }

    rpmi_context_add_group(rctx, grp);

    return 0;
}
