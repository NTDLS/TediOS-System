//SPDX-License-Identifier: GPL-2.0-or-later
//Stands in for "phy_common.h" of b43, for the radio files.
#ifndef LINUX_PHY_COMMON_H_
#define LINUX_PHY_COMMON_H_

#include "b43.h"

#define B43_PHYROUTE_BASE		0x0000
#define B43_PHYROUTE_OFDM_GPHY	0x0400
#define B43_PHYROUTE_EXT_GPHY	0x0800
#define B43_PHYROUTE_N_BMODE	0x0C00

#define B43_PHY_CCK(reg)		((reg) | B43_PHYROUTE_BASE)
#define B43_PHY_N(reg)			((reg) | B43_PHYROUTE_BASE)
#define B43_PHY_N_BMODE(reg)	((reg) | B43_PHYROUTE_N_BMODE)
#define B43_PHY_OFDM(reg)		((reg) | B43_PHYROUTE_OFDM_GPHY)
#define B43_PHY_EXTG(reg)		((reg) | B43_PHYROUTE_EXT_GPHY)

#endif
