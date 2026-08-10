/* SPDX-License-Identifier: GPL-2.0 */

#ifndef __H5000M_MAC_H__
#define __H5000M_MAC_H__

#include <linux/types.h>

#define H5000M_MAC_COUNT 4
#define H5000M_MAC_LEN 6

bool h5000m_mac_board(void);
int h5000m_mac_defaults(u8 macs[H5000M_MAC_COUNT][H5000M_MAC_LEN]);
int h5000m_mac_load(u8 macs[H5000M_MAC_COUNT][H5000M_MAC_LEN]);
int h5000m_mac_ensure_env(void);
int h5000m_mac_save(const u8 macs[H5000M_MAC_COUNT][H5000M_MAC_LEN]);
int h5000m_mac_fixup_fdt(void *fdt);

#endif
