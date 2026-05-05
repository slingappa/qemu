/*
 * Copyright (c) 2024 Ventana Micro Systems Inc.
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2 or later, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "qemu/osdep.h"
#include "qemu/units.h"
#include "system/device_tree.h"
#include "hw/riscv/ventana-cpu.h"

struct VentanaCpuCache {
    int type;
    int level;
    int size;
    int sets;
};
enum VentanaCacheType {
    VENTANA_CACHE_I,
    VENTANA_CACHE_D,
    VENTANA_CACHE_U,
};
enum VentanaCacheId  {
    VENTANA_CACHE_DL1,
    VENTANA_CACHE_IL1,
    VENTANA_CACHE_DL2,
    VENTANA_CACHE_DL3,
    VENTANA_CACHE_ID_MAX,
};

struct VentanaCpuCache ventana_caches[][VENTANA_CACHE_ID_MAX] = {
    /* Veyron V1 */
    {
        {VENTANA_CACHE_D, 1, 65536, 256},
        {VENTANA_CACHE_I, 1, 524288, 1024},
        {VENTANA_CACHE_D, 2, 524288, 2048},
        {VENTANA_CACHE_U, 3, 3145728, 4096}
    },
    /* Veyron V2 */
    {
        {VENTANA_CACHE_D, 1, 131072, 256},
        {VENTANA_CACHE_I, 1, 524288, 1024},
        {VENTANA_CACHE_D, 2, 1048576, 2048},
        {VENTANA_CACHE_U, 3, 4194304, 4096}
    },
    /* Veyron E2 */
    {
        {VENTANA_CACHE_D, 1, 32768, 64},
        {VENTANA_CACHE_I, 1, 131072, 256},
        {VENTANA_CACHE_D, 2, 262144, 512},
        {VENTANA_CACHE_U, 3, 1048576, 1024}
    },
    /* Veyron V4 */
    {
        {VENTANA_CACHE_D, 1, 131072, 256},
        {VENTANA_CACHE_I, 1, 524288, 1024},
        {VENTANA_CACHE_D, 2, 1048576, 2048},
        {VENTANA_CACHE_U, 3, 4194304, 4096}
    },
};

void create_fdt_ventana_cpu_cache(void *fdt, char *clust_name, int veyron_version,
                                  int num_harts, uint32_t *phandle)
{
    int cpu, i;
    uint32_t l2_phandle, l3_phandle;
    struct VentanaCpuCache *caches = &ventana_caches[veyron_version][0];
    char *cpu_name, *l3_name, *l2_name, *cache_name, *cache_p = NULL;
    char *cache_sets = NULL;

    l3_name = g_strdup_printf("%s/l3-cache", clust_name);
    l3_phandle = (*phandle)++;
    qemu_fdt_add_subnode(fdt, l3_name);
    qemu_fdt_setprop_cell(fdt, l3_name, "phandle", l3_phandle);

    for (cpu = 0; cpu < num_harts; cpu++) {
        cpu_name = g_strdup_printf("/cpus/cpu@%d", cpu);
        l2_name = g_strdup_printf("%s/l2-caches", cpu_name);
        l2_phandle = (*phandle)++;
        qemu_fdt_add_subnode(fdt, l2_name);
        qemu_fdt_setprop_cell(fdt, l2_name, "phandle", l2_phandle);
        for (i = 0; i < VENTANA_CACHE_ID_MAX; i++) {
            switch (i) {
            case VENTANA_CACHE_IL1:
            case VENTANA_CACHE_DL1:
                cache_name = cpu_name;
                break;
            case VENTANA_CACHE_DL2:
                cache_name = l2_name;
                break;
            case VENTANA_CACHE_DL3:
                cache_name = l3_name;
                break;
            }

            switch (caches[i].type) {
            case VENTANA_CACHE_I:
                cache_p = g_strdup_printf("i-cache-size");
                cache_sets = g_strdup_printf("i-cache-sets");
                break;
            case VENTANA_CACHE_D:
                cache_p = g_strdup_printf("d-cache-size");
                cache_sets = g_strdup_printf("d-cache-sets");
                break;
            case VENTANA_CACHE_U:
                cache_p = g_strdup_printf("cache-size");
                cache_sets = g_strdup_printf("cache-sets");
                break;
            }

            switch (caches[i].level) {
            case 1:
                qemu_fdt_setprop_cell(fdt, cpu_name,
                                      "next-level-cache",
                                      l2_phandle);
                break;
            case 2:
                qemu_fdt_setprop_cell(fdt, cache_name,
                                      "next-level-cache",
                                      l3_phandle);
                /* Fallthrough */
            case 3:
                qemu_fdt_setprop_string(fdt, cache_name, "compatible",
                                        "cache");
                qemu_fdt_setprop_cell(fdt, cache_name, "cache-level",
                                      caches[i].level);
                break;
            }

            qemu_fdt_setprop_cell(fdt, cache_name, cache_sets,
                                  caches[i].level < 3 ?  caches[i].sets :
                                  caches[i].sets * num_harts);
            qemu_fdt_setprop_cell(fdt, cache_name, cache_p,
                                  caches[i].level < 3 ?  caches[i].size :
                                  caches[i].size * num_harts);
        }
        g_free(cpu_name);
        g_free(l2_name);
    }
}
