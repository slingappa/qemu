/*
 * Ventana BMC
 *
 * Subrahmanya Lingappa <slingappa@ventanamicro.com>
 *
 * Copyright 2025 Ventana Micro Systems.
 *
 * This code is licensed under the GPL version 2 or later.  See
 * the COPYING file in the top-level directory.
 */
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "hw/arm/aspeed.h"
#include "hw/arm/aspeed_soc.h"
#include "hw/misc/led.h"
#include "hw/sensor/tmp105.h"
#include "hw/gpio/pca9552.h"
#include "hw/i2c/i2c_mux_pca954x.h"
#include "hw/gpio/pca9554.h"
#include "hw/sensor/tmp105.h"
#include "hw/nvram/eeprom_at24c.h"
#include "hw/i2c/smbus_eeprom.h"

#define AST2600_EVB_HW_STRAP1 0x000000C0
#define AST2600_EVB_HW_STRAP2 0x00000003

/* Ventana hardware value */
/* TODO: Leave same as EVB for now. */
#define VENTANA_BMC_HW_STRAP1 AST2600_EVB_HW_STRAP1
#define VENTANA_BMC_HW_STRAP2 AST2600_EVB_HW_STRAP2

/* Ventana BMC FRU */
const uint8_t ventana_bmc_fruid[] = {
    0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xfe,
    0x01, 0x0d, 0x19, 0xd4, 0x56, 0x65, 0x6e, 0x74,
    0x61, 0x6e, 0x61, 0x20, 0x4d, 0x69, 0x63, 0x72,
    0x6f, 0x73, 0x79, 0x73, 0x74, 0x65, 0x6d, 0x73,
    0xd1, 0x56, 0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61,
    0x20, 0x42, 0x4d, 0x43, 0x20, 0x42, 0x6f, 0x61,
    0x72, 0x64, 0xcf, 0x56, 0x65, 0x6e, 0x74, 0x61,
    0x6e, 0x61, 0x20, 0x41, 0x53, 0x54, 0x32, 0x36,
    0x30, 0x30, 0xc8, 0x31, 0x31, 0x31, 0x31, 0x32,
    0x32, 0x32, 0x32, 0xc8, 0x33, 0x33, 0x33, 0x33,
    0x34, 0x34, 0x34, 0x34, 0xd1, 0x56, 0x65, 0x6e,
    0x74, 0x61, 0x6e, 0x61, 0x41, 0x53, 0x54, 0x32,
    0x36, 0x30, 0x30, 0x42, 0x4d, 0x43, 0xc0, 0xc1,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa9,
};

/* Ventana BMC Motherboard FRU */
const uint8_t ventana_bmc_mb_fruid[] = {
    0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xfe,
    0x01, 0x0f, 0x19, 0xd4, 0x56, 0x65, 0x6e, 0x74,
    0x61, 0x6e, 0x61, 0x20, 0x4d, 0x69, 0x63, 0x72,
    0x6f, 0x73, 0x79, 0x73, 0x74, 0x65, 0x6d, 0x73,
    0xd7, 0x56, 0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61,
    0x20, 0x42, 0x4d, 0x43, 0x20, 0x4d, 0x6f, 0x74,
    0x68, 0x65, 0x72, 0x62, 0x6f, 0x61, 0x72, 0x64,
    0xdf, 0x56, 0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61,
    0x20, 0x53, 0x79, 0x6e, 0x74, 0x68, 0x65, 0x74,
    0x69, 0x63, 0x20, 0x42, 0x6f, 0x61, 0x72, 0x64,
    0x20, 0x41, 0x53, 0x54, 0x32, 0x36, 0x30, 0x30,
    0xc8, 0x31, 0x31, 0x31, 0x31, 0x32, 0x32, 0x32,
    0x32, 0xc8, 0x33, 0x33, 0x33, 0x33, 0x34, 0x34,
    0x34, 0x34, 0xd0, 0x56, 0x65, 0x6e, 0x74, 0x61,
    0x6e, 0x61, 0x41, 0x53, 0x54, 0x32, 0x36, 0x30,
    0x30, 0x4d, 0x62, 0xc0, 0xc1, 0x00, 0x00, 0x43,
};

/* Ventana BMC PSU0 FRU */
const uint8_t ventana_bmc_psu0_fruid[] = {
    0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xfe,
    0x01, 0x0d, 0x19, 0xd4, 0x56, 0x65, 0x6e, 0x74,
    0x61, 0x6e, 0x61, 0x20, 0x4d, 0x69, 0x63, 0x72,
    0x6f, 0x73, 0x79, 0x73, 0x74, 0x65, 0x6d, 0x73,
    0xd5, 0x56, 0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61,
    0x20, 0x42, 0x4d, 0x43, 0x20, 0x50, 0x53, 0x30,
    0x20, 0x42, 0x6f, 0x61, 0x72, 0x64, 0xcf, 0x56,
    0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61, 0x20, 0x41,
    0x53, 0x54, 0x32, 0x36, 0x30, 0x30, 0xc8, 0x31,
    0x31, 0x31, 0x31, 0x32, 0x32, 0x32, 0x32, 0xc8,
    0x33, 0x33, 0x33, 0x33, 0x34, 0x34, 0x34, 0x34,
    0xd1, 0x56, 0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61,
    0x41, 0x53, 0x54, 0x32, 0x36, 0x30, 0x30, 0x50,
    0x53, 0x30, 0xc0, 0xc1, 0x00, 0x00, 0x00, 0xb1,
};

/* Ventana BMC Storage FRU */
const uint8_t ventana_bmc_storage_fruid[] = {
    0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xfe,
    0x01, 0x0d, 0x19, 0xd4, 0x56, 0x65, 0x6e, 0x74,
    0x61, 0x6e, 0x61, 0x20, 0x4d, 0x69, 0x63, 0x72,
    0x6f, 0x73, 0x79, 0x73, 0x74, 0x65, 0x6d, 0x73,
    0xd3, 0x56, 0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61,
    0x20, 0x42, 0x4d, 0x43, 0x20, 0x53, 0x74, 0x6f,
    0x72, 0x61, 0x67, 0x65, 0xcf, 0x56, 0x65, 0x6e,
    0x74, 0x61, 0x6e, 0x61, 0x20, 0x41, 0x53, 0x54,
    0x32, 0x36, 0x30, 0x30, 0xc8, 0x31, 0x31, 0x31,
    0x31, 0x32, 0x32, 0x32, 0x32, 0xc8, 0x33, 0x33,
    0x33, 0x33, 0x34, 0x34, 0x34, 0x34, 0xd5, 0x56,
    0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61, 0x41, 0x53,
    0x54, 0x32, 0x36, 0x30, 0x30, 0x53, 0x74, 0x6f,
    0x72, 0x61, 0x67, 0x65, 0xc0, 0xc1, 0x00, 0xb3,
};

/* Ventana BMC Riser FRU */
const uint8_t ventana_bmc_riser_fruid[] = {
    0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xfe,
    0x01, 0x0d, 0x19, 0xd4, 0x56, 0x65, 0x6e, 0x74,
    0x61, 0x6e, 0x61, 0x20, 0x4d, 0x69, 0x63, 0x72,
    0x6f, 0x73, 0x79, 0x73, 0x74, 0x65, 0x6d, 0x73,
    0xd1, 0x56, 0x65, 0x6e, 0x74, 0x61, 0x6e, 0x61,
    0x20, 0x42, 0x4d, 0x43, 0x20, 0x52, 0x69, 0x73,
    0x65, 0x72, 0xcf, 0x56, 0x65, 0x6e, 0x74, 0x61,
    0x6e, 0x61, 0x20, 0x41, 0x53, 0x54, 0x32, 0x36,
    0x30, 0x30, 0xc8, 0x31, 0x31, 0x31, 0x31, 0x32,
    0x32, 0x32, 0x32, 0xc8, 0x33, 0x33, 0x33, 0x33,
    0x34, 0x34, 0x34, 0x34, 0xd3, 0x56, 0x65, 0x6e,
    0x74, 0x61, 0x6e, 0x61, 0x41, 0x53, 0x54, 0x32,
    0x36, 0x30, 0x30, 0x52, 0x69, 0x73, 0x65, 0x72,
    0xc0, 0xc1, 0x00, 0x00, 0x00, 0x00, 0x00, 0x57,
};

const size_t ventana_bmc_psu0_fruid_len = sizeof(ventana_bmc_psu0_fruid);
const size_t ventana_bmc_fruid_len = sizeof(ventana_bmc_fruid);
const size_t ventana_bmc_mb_fruid_len = sizeof(ventana_bmc_mb_fruid);
const size_t ventana_bmc_storage_fruid_len = sizeof(ventana_bmc_storage_fruid);
const size_t ventana_bmc_riser_fruid_len = sizeof(ventana_bmc_riser_fruid);

static void i2c_eeprom_init(AspeedSoCState *soc, void *buf,
			    const size_t buf_len, uint32_t bus, uint32_t addr)
{
    uint8_t *eeprom_buf = g_malloc0(32 * 1024);

    memcpy(eeprom_buf, (void *)buf,  buf_len);
    smbus_eeprom_init_one(aspeed_i2c_get_bus(&soc->i2c, bus), addr,
			  eeprom_buf);
}

static void create_pca9552(AspeedSoCState *soc, int bus_id, int addr)
{
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, bus_id),
                            TYPE_PCA9552, addr);
}

static void ventana_bmc_i2c_init(AspeedMachineState *bmc)
{
    AspeedSoCState *soc = bmc->soc;
    DeviceState *dev;

    /*
     * OpenBMC configs instantiate TMP75/TMP421 sensors on buses 0/1.
     * Seed values so virtual sensors have non-zero backing data.
     */
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 0),
                                         TYPE_TMP105, 0x48));
    object_property_set_int(OBJECT(dev), "temperature", 36000, &error_abort);
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 0),
                                         TYPE_TMP105, 0x49));
    object_property_set_int(OBJECT(dev), "temperature", 38000, &error_abort);
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 0),
                                         "tmp421", 0x1f));
    object_property_set_int(OBJECT(dev), "temperature0", 32000, &error_abort);
    object_property_set_int(OBJECT(dev), "temperature1", 30000, &error_abort);

    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 1),
                                         TYPE_TMP105, 0x48));
    object_property_set_int(OBJECT(dev), "temperature", 34000, &error_abort);
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 1),
                                         TYPE_TMP105, 0x49));
    object_property_set_int(OBJECT(dev), "temperature", 35000, &error_abort);
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 1),
                                         "tmp421", 0x1f));
    object_property_set_int(OBJECT(dev), "temperature0", 41000, &error_abort);
    object_property_set_int(OBJECT(dev), "temperature1", 39000, &error_abort);

    i2c_eeprom_init(soc, (void *)ventana_bmc_psu0_fruid,
		    ventana_bmc_psu0_fruid_len, 2, 0x50);
    i2c_eeprom_init(soc, (void *)ventana_bmc_fruid,
		    ventana_bmc_fruid_len, 2, 0x51);
    i2c_eeprom_init(soc, (void *)ventana_bmc_mb_fruid,
		    ventana_bmc_mb_fruid_len, 2, 0x52);
    i2c_eeprom_init(soc, (void *)ventana_bmc_storage_fruid,
		    ventana_bmc_storage_fruid_len, 2, 0x53);
    i2c_eeprom_init(soc, (void *)ventana_bmc_riser_fruid,
		    ventana_bmc_riser_fruid_len, 2, 0x54);
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 2),
                                         TYPE_TMP105, 0x48));
    object_property_set_int(OBJECT(dev), "temperature", 33000, &error_abort);
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 2),
                                         TYPE_TMP105, 0x49));
    object_property_set_int(OBJECT(dev), "temperature", 37000, &error_abort);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 2),
                            TYPE_TMP105, 0x58);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 2),
                            TYPE_TMP105, 0x59);

    create_pca9552(soc, 3, 0x44);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 3),
                            TYPE_TMP105, 0x4d);

    at24c_eeprom_init(aspeed_i2c_get_bus(&soc->i2c, 4), 0x50, 64 * KiB);
    create_pca9552(soc, 4, 0x70);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 4), "adm1272", 0x14);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 4), "adm1272", 0x16);

    create_pca9552(soc, 5, 0x70);
    create_pca9552(soc, 5, 0x72);

    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 6),
                            TYPE_TMP105, 0x6a);
    /* Missing model: nxp,pcf85263 @ 0x51 , but ds1338 works enough */
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 6), "ds1338", 0x51);

    create_pca9552(soc, 7, 0x30);
    create_pca9552(soc, 7, 0x31);
    create_pca9552(soc, 7, 0x32);
    create_pca9552(soc, 7, 0x33);
    create_pca9552(soc, 7, 0x60);
    create_pca9552(soc, 7, 0x61);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 7),
                            TYPE_TMP105, 0x6a);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 7), "dps310", 0x76);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 7), TYPE_TMP105,
                     0x48);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 7), "max31785", 0x52);
    at24c_eeprom_init(aspeed_i2c_get_bus(&soc->i2c, 7), 0x50, 64 * KiB);
    at24c_eeprom_init(aspeed_i2c_get_bus(&soc->i2c, 7), 0x51, 64 * KiB);

    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 8), "max31785", 0x20);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 8), "max31785", 0x2f);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 8), TYPE_TMP105,
                     0x35);
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 8),
                                         TYPE_TMP105, 0x48));
    object_property_set_int(OBJECT(dev), "temperature", 29000, &error_abort);
    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 8),
                                         TYPE_TMP105, 0x4c));
    object_property_set_int(OBJECT(dev), "temperature", 42000, &error_abort);
    at24c_eeprom_init(aspeed_i2c_get_bus(&soc->i2c, 8), 0x50, 64 * KiB);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 8), TYPE_TMP105,
                     0x6a);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 8), TYPE_TMP105,
                     0x76);
    create_pca9552(soc, 8, 0x71);
    create_pca9552(soc, 8, 0x77);

    at24c_eeprom_init(aspeed_i2c_get_bus(&soc->i2c, 9), 0x50, 64 * KiB);
    at24c_eeprom_init(aspeed_i2c_get_bus(&soc->i2c, 9), 0x51, 64 * KiB);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 9), TYPE_TMP105,
                     0x6a);
    create_pca9552(soc, 9, 0x70);
    create_pca9552(soc, 9, 0x71);

    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 10), TYPE_TMP105,
                     0x6a);

    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 11), TYPE_TMP105,
                     0x6a);

    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 12), TYPE_TMP105,
                     0x6a);

    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 13),
                                         "emc1413", 0x4c));
    object_property_set_int(OBJECT(dev), "temperature0", 31000, &error_abort);
    object_property_set_int(OBJECT(dev), "temperature1", 28000, &error_abort);
    object_property_set_int(OBJECT(dev), "temperature2", 20000, &error_abort);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 13), TYPE_TMP105,
                     0x6a);

    dev = DEVICE(i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 13),
                                         "emc1413", 0x7c));
    object_property_set_int(OBJECT(dev), "temperature0", 31000, &error_abort);
    object_property_set_int(OBJECT(dev), "temperature1", 28000, &error_abort);
    object_property_set_int(OBJECT(dev), "temperature2", 20000, &error_abort);

    at24c_eeprom_init(aspeed_i2c_get_bus(&soc->i2c, 14), 0x50, 64 * KiB);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 14), TYPE_TMP105,
                     0x35);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 14), TYPE_TMP105,
                     0x6a);

    create_pca9552(soc, 15, 0x22);
    i2c_slave_create_simple(aspeed_i2c_get_bus(&soc->i2c, 15), TYPE_TMP105,
                     0x6a);
}

static void aspeed_machine_ventana_bmc_class_init(ObjectClass *oc,
                                                      const void *data)
{
    MachineClass *mc = MACHINE_CLASS(oc);
    AspeedMachineClass *amc = ASPEED_MACHINE_CLASS(oc);

    mc->desc       = "Ventana AST2600 BMC (Cortex-A7)";
    amc->soc_name  = "ast2600-a3";
    amc->hw_strap1 = VENTANA_BMC_HW_STRAP1;
    amc->hw_strap2 = VENTANA_BMC_HW_STRAP2;
    amc->fmc_model = "mx66u51235f";
    amc->spi_model = "mx66u51235f";
    amc->num_cs    = 1;
    amc->macs_mask = ASPEED_MAC0_ON | ASPEED_MAC1_ON | ASPEED_MAC2_ON |
                     ASPEED_MAC3_ON;
    amc->i2c_init  = ventana_bmc_i2c_init;
    mc->default_ram_size = 2 * GiB;
    aspeed_machine_class_init_cpus_defaults(mc);
};
static const TypeInfo aspeed_ast2600_ventana_bmc_types[] = {
    {

        .name          = MACHINE_TYPE_NAME("ventana-bmc"),
        .parent        = TYPE_ASPEED_MACHINE,
        .class_init    = aspeed_machine_ventana_bmc_class_init,
    }
};

DEFINE_TYPES(aspeed_ast2600_ventana_bmc_types)
