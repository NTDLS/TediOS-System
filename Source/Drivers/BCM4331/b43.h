//SPDX-License-Identifier: GPL-2.0-or-later
//Stands in for "b43.h" of b43, and for what else of Linux the radio files use: only as much as they need. The functions are in Radio.cpp.
#ifndef LINUX_B43_H_
#define LINUX_B43_H_

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef int s32;
typedef signed char s8;
typedef short s16;

#ifndef __cplusplus
#define bool _Bool
#define true 1
#define false 0
#define NULL ((void *)0)
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef __SIZE_TYPE__ size_t;
#ifndef va_start	//The kernel's headers have these.
typedef __builtin_va_list va_list;
#define va_start(list, last)	__builtin_va_start(list, last)
#define va_arg(list, type)		__builtin_va_arg(list, type)
#define va_end(list)			__builtin_va_end(list)
#endif
#define max(a, b)				((a) > (b) ? (a) : (b))
#define BUILD_BUG_ON(x)			_Static_assert(!(x), "")
#define B43_MMIO_PSM_PHY_HDR	0x492
#define B43_PSM_HDR_MAC_PHY_FORCE_CLK	0x00000004
#define ARRAY_SIZE(a)			(sizeof(a) / sizeof((a)[0]))
#define EIO						5
#define ENOMEM					12
#define EINVAL					22
#define EOPNOTSUPP				95
#define ESRCH					3
#define GFP_KERNEL				0

#define B43_MMIO_MACCTL			0x120
#define B43_MMIO_PHY_VER		0x3E0
#define B43_MMIO_PHY_CONTROL	0x3FC
#define B43_MMIO_PHY_DATA		0x3FE
#define B43_MMIO_RADIO24_CONTROL	0x3D8
#define B43_MMIO_RADIO24_DATA	0x3DA
#define B43_MMIO_TSF_CLK_FRAC_LOW	0x62E
#define B43_MMIO_TSF_CLK_FRAC_HIGH	0x630
#define B43_MACCTL_ENABLED		0x00000001
#define B43_BCMA_CLKCTLST_80211_PLL_REQ	0x00000100
#define B43_BCMA_CLKCTLST_PHY_PLL_REQ	0x00000200
#define B43_BCMA_CLKCTLST_80211_PLL_ST	0x01000000
#define B43_BCMA_CLKCTLST_PHY_PLL_ST	0x02000000

enum { B43_BUS_BCMA, B43_BUS_SSB };
enum { NL80211_BAND_2GHZ, NL80211_BAND_5GHZ };
enum nl80211_channel_type { NL80211_CHAN_NO_HT };
enum b43_txpwr_result { B43_TXPWR_RES_NEED_ADJUST, B43_TXPWR_RES_DONE };

struct ieee80211_channel {
	int band;
	u16 hw_value;
	u16 center_freq;
};
struct cfg80211_chan_def {
	struct ieee80211_channel *chan;
};
struct ieee80211_conf {
	struct cfg80211_chan_def chandef;
};
struct ieee80211_hw {
	struct ieee80211_conf conf;
};
struct b43_wl {
	struct ieee80211_hw *hw;
};

//The calibration values of the card.
struct ssb_sprom_core_pwr_info {
	u8 itssi_2g, itssi_5g;
	u8 maxpwr_2g, maxpwr_5gl, maxpwr_5g, maxpwr_5gh;
	u16 pa_2g[4], pa_5gl[4], pa_5g[4], pa_5gh[4];
};
struct ssb_sprom {
	u8 revision;
	u8 il0mac[6];
	struct ssb_sprom_core_pwr_info core_pwr_info[4];
	struct {
		struct {
			u8 tssipos, extpa_gain, pdet_range, tr_iso, antswlut;
		} ghz2, ghz5;
	} fem;
};

struct bcma_drv_cc {
	int unused;
};
struct bcma_bus {
	struct bcma_drv_cc drv_cc;
};
struct bcma_device {
	struct bcma_bus *bus;
};
struct b43_bus_dev {
	int bus_type;
	struct bcma_device *bdev;
	struct ssb_sprom *bus_sprom;
};

struct b43_wldev;
struct b43_phy_operations {
	int (*allocate)(struct b43_wldev *dev);
	void (*free)(struct b43_wldev *dev);
	void (*prepare_structs)(struct b43_wldev *dev);
	int (*init)(struct b43_wldev *dev);
	void (*phy_maskset)(struct b43_wldev *dev, u16 reg, u16 mask, u16 set);
	u16 (*radio_read)(struct b43_wldev *dev, u16 reg);
	void (*radio_write)(struct b43_wldev *dev, u16 reg, u16 value);
	void (*software_rfkill)(struct b43_wldev *dev, bool blocked);
	void (*switch_analog)(struct b43_wldev *dev, bool on);
	int (*switch_channel)(struct b43_wldev *dev, unsigned int new_channel);
	unsigned int (*get_default_chan)(struct b43_wldev *dev);
	enum b43_txpwr_result (*recalc_txpower)(struct b43_wldev *dev, bool ignore_tssi);
	void (*adjust_txpower)(struct b43_wldev *dev);
};

struct b43_phy_ht;
struct b43_phy {
	struct b43_phy_ht *ht;
	const struct b43_phy_operations *ops;
	struct cfg80211_chan_def *chandef;
	unsigned int channel;
	u16 radio_ver;
	u16 rev;				//Of the PHY.
};
struct b43_wldev {
	struct b43_bus_dev *dev;
	struct b43_wl *wl;
	struct b43_phy phy;
};

u16 b43_read16(struct b43_wldev *dev, u16 offset);
u32 b43_read32(struct b43_wldev *dev, u16 offset);
void b43_write16(struct b43_wldev *dev, u16 offset, u16 value);
void b43_write16f(struct b43_wldev *dev, u16 offset, u16 value);
void b43_write32(struct b43_wldev *dev, u16 offset, u32 value);
u16 b43_phy_read(struct b43_wldev *dev, u16 reg);
void b43_phy_write(struct b43_wldev *dev, u16 reg, u16 value);
void b43_phy_mask(struct b43_wldev *dev, u16 reg, u16 mask);
void b43_phy_set(struct b43_wldev *dev, u16 reg, u16 set);
void b43_phy_maskset(struct b43_wldev *dev, u16 reg, u16 mask, u16 set);
u16 b43_radio_read(struct b43_wldev *dev, u16 reg);
void b43_radio_write(struct b43_wldev *dev, u16 reg, u16 value);
void b43_radio_mask(struct b43_wldev *dev, u16 reg, u16 mask);
void b43_radio_set(struct b43_wldev *dev, u16 reg, u16 set);
void b43_radio_maskset(struct b43_wldev *dev, u16 reg, u16 mask, u16 set);
bool b43_radio_wait_value(struct b43_wldev *dev, u16 offset, u16 mask, u16 value, int delay, int timeout);
void b43_phy_force_clock(struct b43_wldev *dev, bool force);
void b43_mac_phy_clock_set(struct b43_wldev *dev, bool on);
void b43_mac_switch_freq(struct b43_wldev *dev, u8 spurmode);
void b43_wireless_core_phy_pll_reset(struct b43_wldev *dev);
int b43_switch_channel(struct b43_wldev *dev, unsigned int new_channel);
int b43_current_band(struct b43_wl *wl);
void b43_log(const char *sMessage);
void bcma_core_pll_ctl(struct bcma_device *core, u32 req, u32 status, bool on);
void bcma_pmu_spuravoid_pllupdate(struct bcma_drv_cc *cc, int spuravoid);
enum nl80211_channel_type cfg80211_get_chandef_type(const struct cfg80211_chan_def *chandef);

void udelay(unsigned int microseconds);
void msleep(unsigned int milliseconds);
void usleep_range(unsigned int min, unsigned int max);
void *b43_alloc(unsigned long bytes);
void kfree(void *memory);
void *memset(void *to, int value, __SIZE_TYPE__ bytes);

#define kzalloc(bytes, flags)	b43_alloc(bytes)
//The messages of the radio files have no values that matter.
#define b43err(wl, message, ...)	b43_log(message)
#define b43warn(wl, message, ...)	b43_log(message)
#define b43info(wl, message, ...)	b43_log(message)
#define b43dbg(wl, message, ...)	do { } while(0)
#define B43_WARN_ON(x)			((x) ? (b43_log("warning"), 1) : 0)
#define WARN_ON(x)				B43_WARN_ON(x)

extern const struct b43_phy_operations b43_phyops_ht;

#ifdef __cplusplus
}
#endif

#include "phy_common.h"
#endif
