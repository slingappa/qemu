/*
 * Ventana Synthetic machine interface
 *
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

#ifndef HW_VENTANA_CPU_H
#define HW_VENTANA_CPU_H

enum VentanaVeyronVersion {
    VENTANA_VEYRON_V1,
    VENTANA_VEYRON_V2,
    VENTANA_VEYRON_E2,
};

void create_fdt_ventana_cpu_cache(void *fdt, char *clust_name, int veyron_version,
                                  int num_harts, uint32_t *phandle);

#endif
