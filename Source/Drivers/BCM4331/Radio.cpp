////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _RADIO_CPP_
#define _RADIO_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Radio.h"
#include "b43.h"
#include "phy_ht.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RADIO_2059				0x2059
#define SHARED_CHANNEL			0x00A0

//Registers of the first core.
#define PMU_CONTROL				0x0600
#define PMU_CONTROL_UPDATE		0x00000400
#define PMU_CHIP_ADDRESS		0x0650
#define PMU_CHIP_DATA			0x0654
#define PMU_PLL_ADDRESS			0x0660
#define PMU_PLL_DATA			0x0664

#define WRITES_IN_ROW			64

static Chip *gChip;
static struct b43_wldev gDevice;
static struct b43_wl gWl;
static struct ieee80211_hw gHw;
static struct ieee80211_channel gChannel;
static struct b43_phy_ht gHt;
static struct b43_bus_dev gBusDevice;
static struct bcma_bus gBus;
static struct bcma_device gCore;
static uint gWrites;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The registers of the core for Wi-Fi.
u16 b43_read16(struct b43_wldev *, u16 offset)
{
	return gChip->Read16(offset);
}

u32 b43_read32(struct b43_wldev *, u16 offset)
{
	return gChip->Read(offset);
}

void b43_write16(struct b43_wldev *, u16 offset, u16 value)
{
	gChip->Write16(offset, value);
}

//Reading it back makes sure that it has arrived.
void b43_write16f(struct b43_wldev *, u16 offset, u16 value)
{
	gChip->Write16(offset, value);
	(void)gChip->Read16(offset);
}

void b43_write32(struct b43_wldev *, u16 offset, u32 value)
{
	gChip->Write(offset, value);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

u16 b43_phy_read(struct b43_wldev *dev, u16 reg)
{
	gWrites = 0;
	b43_write16f(dev, B43_MMIO_PHY_CONTROL, reg);
	return b43_read16(dev, B43_MMIO_PHY_DATA);
}

//The chip can not take many writes in a row.
static void CountWrite(struct b43_wldev *dev)
{
	if(++gWrites > WRITES_IN_ROW)
	{
		(void)b43_read16(dev, B43_MMIO_PHY_VER);
		gWrites = 1;
	}
}

void b43_phy_write(struct b43_wldev *dev, u16 reg, u16 value)
{
	CountWrite(dev);
	b43_write16f(dev, B43_MMIO_PHY_CONTROL, reg);
	b43_write16(dev, B43_MMIO_PHY_DATA, value);
}

void b43_phy_maskset(struct b43_wldev *dev, u16 reg, u16 mask, u16 set)
{
	dev->phy.ops->phy_maskset(dev, reg, mask, set);
}

void b43_phy_mask(struct b43_wldev *dev, u16 reg, u16 mask)
{
	b43_phy_maskset(dev, reg, mask, 0);
}

void b43_phy_set(struct b43_wldev *dev, u16 reg, u16 set)
{
	b43_phy_maskset(dev, reg, 0xFFFF, set);
}

u16 b43_radio_read(struct b43_wldev *dev, u16 reg)
{
	gWrites = 0;
	return dev->phy.ops->radio_read(dev, reg);
}

void b43_radio_write(struct b43_wldev *dev, u16 reg, u16 value)
{
	CountWrite(dev);
	dev->phy.ops->radio_write(dev, reg, value);
}

void b43_radio_maskset(struct b43_wldev *dev, u16 reg, u16 mask, u16 set)
{
	b43_radio_write(dev, reg, (u16)((b43_radio_read(dev, reg) & mask) | set));
}

void b43_radio_mask(struct b43_wldev *dev, u16 reg, u16 mask)
{
	b43_radio_maskset(dev, reg, mask, 0);
}

void b43_radio_set(struct b43_wldev *dev, u16 reg, u16 set)
{
	b43_radio_maskset(dev, reg, 0xFFFF, set);
}

bool b43_radio_wait_value(struct b43_wldev *dev, u16 offset, u16 mask, u16 value, int delay, int timeout)
{
	for(int iWaited = 0; iWaited < timeout; iWaited += delay)
	{
		if((b43_radio_read(dev, offset) & mask) == value)
		{
			return true;
		}
		udelay((unsigned int)delay);
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Clocks.
void b43_phy_force_clock(struct b43_wldev *, bool force)
{
	gChip->ForceClock(force);
}

void b43_mac_phy_clock_set(struct b43_wldev *, bool on)
{
	gChip->SetMacPhyClock(on);
}

//The clock of the timer of the MAC has to follow the one of the PHY.
void b43_mac_switch_freq(struct b43_wldev *dev, u8 spurmode)
{
	b43_write16(dev, B43_MMIO_TSF_CLK_FRAC_LOW, (spurmode == 2) ? 0x1862 : (spurmode == 1) ? 0x3E70 : 0x6666);
	b43_write16(dev, B43_MMIO_TSF_CLK_FRAC_HIGH, 6);
}

void b43_wireless_core_phy_pll_reset(struct b43_wldev *)
{
	gChip->WriteCommon(PMU_CHIP_ADDRESS, 0);
	const uint uValue = gChip->ReadCommon(PMU_CHIP_DATA) & ~0x4u;
	gChip->WriteCommon(PMU_CHIP_DATA, uValue);
	gChip->WriteCommon(PMU_CHIP_DATA, uValue | 0x4);
	gChip->WriteCommon(PMU_CHIP_DATA, uValue);
}

void bcma_core_pll_ctl(struct bcma_device *, u32 req, u32 status, bool on)
{
	gChip->PllControl(req, status, on);
}

//Moves the clock of the chip away from channels that it would disturb.
void bcma_pmu_spuravoid_pllupdate(struct bcma_drv_cc *, int spuravoid)
{
	gChip->WriteCommon(PMU_PLL_ADDRESS, 0);
	gChip->WriteCommon(PMU_PLL_DATA, (spuravoid > 0) ? 0x11500014 : 0x11100014);
	gChip->WriteCommon(PMU_PLL_ADDRESS, 2);
	gChip->WriteCommon(PMU_PLL_DATA, (spuravoid == 2) ? 0x0FC00A08 : (spuravoid == 1) ? 0x0F600A08 : 0x03000A08);
	gChip->WriteCommon(PMU_CONTROL, gChip->ReadCommon(PMU_CONTROL) | PMU_CONTROL_UPDATE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int b43_current_band(struct b43_wl *)
{
	return NL80211_BAND_2GHZ;
}

enum nl80211_channel_type cfg80211_get_chandef_type(const struct cfg80211_chan_def *)
{
	return NL80211_CHAN_NO_HT;
}

//Tells the program of the MAC the channel, then changes it.
int b43_switch_channel(struct b43_wldev *dev, unsigned int new_channel)
{
	gChannel.hw_value = (u16)new_channel;
	gChannel.center_freq = (u16)((new_channel == 14) ? 2484 : 2407 + 5 * new_channel);
	gChip->SetShared(SHARED_CHANNEL, (ushort)new_channel);
	const int iError = dev->phy.ops->switch_channel(dev, new_channel);
	if(!iError)
	{
		dev->phy.channel = new_channel;
		msleep(8);
	}
	return iError;
}

void b43_log(const char *sMessage)
{
	Serial->Log("Wi-Fi: radio: %s", sMessage);
}

void udelay(unsigned int microseconds)
{
	gChip->Pause(microseconds);
}

void msleep(unsigned int milliseconds)
{
	Sleep(milliseconds);
}

void usleep_range(unsigned int min, unsigned int)
{
	gChip->Pause(min);
}

void *b43_alloc(unsigned long bytes)
{
	return calloc(bytes, 1);
}

void kfree(void *memory)
{
	free(memory);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Radio::Start(Chip *pChip)
{
	gChip = pChip;
	gCore.bus = &gBus;
	gBusDevice.bus_type = B43_BUS_BCMA;
	gBusDevice.bdev = &gCore;
	gBusDevice.bus_sprom = pChip->Calibration();
	gChannel.band = NL80211_BAND_2GHZ;
	gHw.conf.chandef.chan = &gChannel;
	gWl.hw = &gHw;
	gDevice.dev = &gBusDevice;
	gDevice.wl = &gWl;
	gDevice.phy.ht = &gHt;
	gDevice.phy.ops = &b43_phyops_ht;
	gDevice.phy.chandef = &gHw.conf.chandef;
	gDevice.phy.channel = 1;
	gDevice.phy.radio_ver = RADIO_2059;
	gDevice.phy.rev = pChip->Read16(B43_MMIO_PHY_VER) & 0x0F;

	b43_phyops_ht.prepare_structs(&gDevice);
	b43_phyops_ht.switch_analog(&gDevice, true);
	b43_phyops_ht.software_rfkill(&gDevice, false);		//Switches the radio on.
	if(b43_phyops_ht.init(&gDevice))
	{
		return false;
	}
	return SetChannel(1);
}

bool Radio::SetChannel(uint uChannel)
{
	return !b43_switch_channel(&gDevice, uChannel);
}

void Radio::Stop(void)
{
	b43_phyops_ht.software_rfkill(&gDevice, true);
	b43_phyops_ht.switch_analog(&gDevice, false);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
