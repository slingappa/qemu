 #ifndef __VMSBMC_INIT_H
 #define __VMSBMC_INIT_H

void init_remote_i2c(void);
void init_bmc_queues(void *priv);
int send_msg_on_socket(const char *sock, void *msg);

#endif // __VMSBMC_INIT_H
