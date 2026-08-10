// SPDX-License-Identifier: GPL-2.0

#include <dm.h>
#include <env.h>
#include <mmc.h>
#include <net.h>
#include <linux/libfdt.h>
#include <u-boot/sha256.h>

#include "h5000m_mac.h"
#include "mmc_helper.h"

static const char * const h5000m_mac_env[H5000M_MAC_COUNT] = {
	"ethaddr", "eth1addr", "wifi0addr", "wifi1addr",
};

bool h5000m_mac_board(void)
{
	return ofnode_read_bool(ofnode_root(), "hiveton,h5000m");
}

static void h5000m_mac_add(const u8 *base, u32 add, u8 *out)
{
	u32 nic;

	memcpy(out, base, H5000M_MAC_LEN);
	nic = ((u32)base[3] << 16) | ((u32)base[4] << 8) | base[5];
	nic = (nic + add) & 0xffffff;
	out[3] = nic >> 16;
	out[4] = nic >> 8;
	out[5] = nic;
}

int h5000m_mac_defaults(u8 macs[H5000M_MAC_COUNT][H5000M_MAC_LEN])
{
	struct mmc *mmc;
	u8 digest[SHA256_SUM_LEN];
	char cid[34];
	int i;

	mmc = _mmc_get_dev(CONFIG_MTK_BOOTMENU_MMC_DEV_INDEX, 0, false);
	if (!mmc)
		return -ENODEV;

	/* Match OpenWrt's sha256sum(/sys/class/block/mmcblk0/device/cid). */
	snprintf(cid, sizeof(cid), "%08x%08x%08x%08x\n",
		 mmc->cid[0], mmc->cid[1], mmc->cid[2], mmc->cid[3]);
	sha256_csum_wd((const u8 *)cid, strlen(cid), digest, CHUNKSZ_SHA256);

	memcpy(macs[0], digest, H5000M_MAC_LEN);
	macs[0][0] = (macs[0][0] | 0x02) & 0xfe;
	for (i = 1; i < H5000M_MAC_COUNT; i++)
		h5000m_mac_add(macs[0], i, macs[i]);

	return 0;
}

int h5000m_mac_load(u8 macs[H5000M_MAC_COUNT][H5000M_MAC_LEN])
{
	u8 defaults[H5000M_MAC_COUNT][H5000M_MAC_LEN];
	int i, ret;

	ret = h5000m_mac_defaults(defaults);
	if (ret)
		return ret;

	for (i = 0; i < H5000M_MAC_COUNT; i++) {
		if (!eth_env_get_enetaddr(h5000m_mac_env[i], macs[i]) ||
		    !is_valid_ethaddr(macs[i]))
			memcpy(macs[i], defaults[i], H5000M_MAC_LEN);
	}

	return 0;
}

int h5000m_mac_ensure_env(void)
{
	u8 macs[H5000M_MAC_COUNT][H5000M_MAC_LEN];
	u8 current[H5000M_MAC_LEN];
	bool changed = false;
	int i, ret;

	ret = h5000m_mac_defaults(macs);
	if (ret)
		return ret;

	for (i = 0; i < H5000M_MAC_COUNT; i++) {
		if (eth_env_get_enetaddr(h5000m_mac_env[i], current) &&
		    is_valid_ethaddr(current))
			continue;
		ret = eth_env_set_enetaddr(h5000m_mac_env[i], macs[i]);
		if (ret)
			return ret;
		changed = true;
	}

	/* Persist the CID-derived defaults once.  Subsequent boots do not write
	 * the eMMC again unless the user explicitly changes an address.
	 */
	return changed ? env_save() : 0;
}

int h5000m_mac_save(const u8 macs[H5000M_MAC_COUNT][H5000M_MAC_LEN])
{
	char value[ARP_HLEN_ASCII + 1];
	int i, ret;

	for (i = 0; i < H5000M_MAC_COUNT; i++) {
		if (!is_valid_ethaddr(macs[i]))
			return -EINVAL;

		/* eth_env_set_enetaddr() is create-only and returns -EEXIST for
		 * an existing valid address.  This page intentionally edits MACs,
		 * so format the validated address and use env_set() for overwrite.
		 */
		snprintf(value, sizeof(value), "%pM", macs[i]);
		ret = env_set(h5000m_mac_env[i], value);
		if (ret)
			return ret;
	}

	return env_save();
}

int h5000m_mac_fixup_fdt(void *fdt)
{
	static const char * const props[H5000M_MAC_COUNT] = {
		"h5000m,lan-mac-address",
		"h5000m,wan-mac-address",
		"h5000m,wifi0-mac-address",
		"h5000m,wifi1-mac-address",
	};
	u8 macs[H5000M_MAC_COUNT][H5000M_MAC_LEN];
	int chosen, i, ret;

	if (!h5000m_mac_board())
		return 0;

	ret = h5000m_mac_load(macs);
	if (ret)
		return ret;

	chosen = fdt_path_offset(fdt, "/chosen");
	if (chosen < 0)
		return chosen;

	for (i = 0; i < H5000M_MAC_COUNT; i++) {
		ret = fdt_setprop(fdt, chosen, props[i], macs[i],
				  H5000M_MAC_LEN);
		if (ret)
			return ret;
	}

	printf("H5000M: passed LAN/WAN/Wi-Fi MAC addresses to Linux\n");
	return 0;
}
