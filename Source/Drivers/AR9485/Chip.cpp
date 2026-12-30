////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _CHIP_CPP_
#define _CHIP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The chip Atheros AR9485, see Chip.h. What to write where, and in which order, is from FreeBSD: sys/contrib/dev/ath/ath_hal/ar9300, mostly ar9300_reset.c and
        ar9300_eeprom.c. Only the steps for this chip and for channels of 20 MHz at 2.4 GHz are here.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Chip.h"
#include "Registers.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define REGISTER_PAGES		24			//Up to 0x18000.
#define REGISTER_PAGE		0x1000

#define MAC_CLOCK			44			//Ticks in a microsecond.
#define SLOT_SHORT			9			//Microseconds.
#define SLOT_LONG			20
#define ACK_TIMEOUT			64			//How long a confirmation can take.
#define CTS_TIMEOUT			48

#define RESET_TIME			20000		//Microseconds, at most.
#define CALIBRATE_TIME		100000
#define NOISE_TIME			20000
#define ACTIVE_TIME			100			//Until the baseband works.
#define STOP_TIME			10000

#define NOISE_MEASURE		10000		//Milliseconds between two measurements of the noise.
#define NOISE_WAIT			250
#define NOISE_NOMINAL		(-110)
#define NOISE_MAX			(-95)
#define NOISE_MIN			(-125)
#define NOISE_LIMIT			(-50)

#define QUEUES				10
#define KEYS				128
#define KEY_BYTES			32

#define IQ_SCALE			(1 << 15)
#define IQ_DELAY			32
#define IQ_MAX_MAGNITUDE	11
#define IQ_MAX_PHASE		10
#define IQ_LOG_SAMPLES		10

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint Chip::Read(uint uRegister)
{
	const uint uValue = *(volatile uint *)(pRegisters + uRegister);
	KeepOrder();
	return uValue;
}

void Chip::Write(uint uRegister, uint uValue)
{
	KeepOrder();
	*(volatile uint *)(pRegisters + uRegister) = uValue;
}

void Chip::Change(uint uRegister, uint uMask, uint uBits)
{
	this->Write(uRegister, (this->Read(uRegister) & ~uMask) | uBits);
}

uint Chip::GetPart(uint uRegister, uint uMask)
{
	return (this->Read(uRegister) & uMask) >> __builtin_ctz(uMask);
}

void Chip::SetPart(uint uRegister, uint uMask, uint uValue)
{
	this->Change(uRegister, uMask, (uValue << __builtin_ctz(uMask)) & uMask);
}

void Chip::Pause(uint uMicroseconds)
{
	const ui64 uStart = GetMicroseconds();
	while(GetMicroseconds() - uStart < uMicroseconds);
}

//Until the bits of the mask have this value. False if that takes too long.
bool Chip::Wait(uint uRegister, uint uMask, uint uValue, uint uMicroseconds)
{
	const ui64 uStart = GetMicroseconds();
	for(;;)
	{
		if((this->Read(uRegister) & uMask) == uValue)
		{
			return true;
		}
		if(GetMicroseconds() - uStart > uMicroseconds)
		{
			return false;
		}
		this->Pause(5);
	}
}

//For registers that do not take every write.
void Chip::WriteUntilSet(uint uRegister, uint uValue)
{
	for(uint uTry = 0; uTry < 100; uTry++)
	{
		this->Write(uRegister, uValue);
		if(this->Read(uRegister) == uValue)
		{
			return;
		}
		this->Pause(10);
	}
}

void Chip::WriteTable(const CHIPWORD *pTable, uint uCount)
{
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		this->Write(pTable[uIndex].uRegister, pTable[uIndex].uValue);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Chip::ReadInside(uint uWord, uint *pOut)
{
	(void)this->Read(OTP_MEM_START_ADDRESS + uWord * 4); //This starts it.
	if(!this->Wait(OTP_STATUS0_OTP_SM_BUSY, 7, 4, 1000))
	{
		return false;
	}
	*pOut = this->Read(OTP_STATUS1_EFUSE_READ_DATA);
	return true;
}

bool Chip::ReadOutside(uint uWord, uint *pOut)
{
	(void)this->Read(AR9300_EEPROM_OFFSET + uWord * 4);
	if(!this->Wait(AR_EEPROM_STATUS_DATA, AR_EEPROM_STATUS_DATA_BUSY | AR_EEPROM_STATUS_DATA_PROT_ACCESS, 0, 1000))
	{
		return false;
	}
	*pOut = this->Read(AR_EEPROM_STATUS_DATA) & AR_EEPROM_STATUS_DATA_VAL;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Resets the MAC and the baseband. bAll: also what the bus side has of them, for when a transfer does not end. The clock must run.
void Chip::ResetParts(bool bAll)
{
	this->Write(AR_WA, uBusSetup);
	this->Pause(10);
	this->Write(AR_RTC_FORCE_WAKE, AR_RTC_FORCE_WAKE_EN | AR_RTC_FORCE_WAKE_ON_INT);
	if(this->Read(AR_INTR_SYNC_CAUSE) & (AR9300_INTR_SYNC_LOCAL_TIMEOUT | AR9300_INTR_SYNC_RADM_CPL_TIMEOUT))
	{
		this->Write(AR_INTR_SYNC_ENABLE, 0);
		this->Write(AR_RC, AR_RC_HOSTIF);
	}
	this->Write(AR_RTC_RC, AR_RTC_RC_MAC_WARM | (bAll ? AR_RTC_RC_MAC_COLD : 0));
	this->Pause(50);
	this->Write(AR_RTC_RC, 0);
	if(!this->Wait(AR_RTC_RC, AR_RTC_RC_M, 0, RESET_TIME))
	{
		Serial->Log("Wi-Fi: the reset of the chip does not end.");
	}
	this->Write(AR_RC, 0);
}

//The reset of everything.
bool Chip::RestartClock(void)
{
	this->Write(AR_WA, uBusSetup);
	this->Pause(10);
	this->Write(AR_RTC_FORCE_WAKE, AR_RTC_FORCE_WAKE_EN | AR_RTC_FORCE_WAKE_ON_INT);
	this->Write(AR_RTC_RESET, 0);
	this->Pause(2);
	this->Write(AR_RTC_RESET, AR_RTC_RESET_EN);
	if(!this->Wait(AR_RTC_STATUS, AR_RTC_STATUS_M, AR_RTC_STATUS_ON, RESET_TIME))
	{
		return false;
	}
	this->ResetParts(false);
	return true;
}

bool Chip::Wake(void)
{
	this->Write(AR_WA, uBusSetup);
	this->Pause(10);
	if((this->Read(AR_RTC_STATUS) & AR_RTC_STATUS_M) == AR_RTC_STATUS_SHUTDOWN && !this->RestartClock())
	{
		return false;
	}
	for(uint uTry = 0; uTry < 200; uTry++)
	{
		this->Set(AR_RTC_FORCE_WAKE, AR_RTC_FORCE_WAKE_EN);
		this->Pause(50);
		if((this->Read(AR_RTC_STATUS) & AR_RTC_STATUS_M) == AR_RTC_STATUS_ON)
		{
			this->Clear(AR_STA_ID1, AR_STA_ID1_PWR_SAV);
			return true;
		}
	}
	return false;
}

//The clock for the baseband, from the crystal with 40 MHz.
void Chip::StartPll(void)
{
	this->SetPart(AR_PHY_BB_DPLL2, AR_PHY_BB_DPLL2_PLL_PWD, 1);
	this->SetPart(AR_PHY_BB_DPLL2, AR_PHY_BB_DPLL2_KD, 0x40);
	this->SetPart(AR_PHY_BB_DPLL2, AR_PHY_BB_DPLL2_KI, 4);
	this->SetPart(AR_PHY_BB_DPLL1, AR_PHY_BB_DPLL1_REFDIV, 5);
	this->SetPart(AR_PHY_BB_DPLL1, AR_PHY_BB_DPLL1_NINI, 0x58);
	this->SetPart(AR_PHY_BB_DPLL1, AR_PHY_BB_DPLL1_NFRAC, 0);
	this->SetPart(AR_PHY_BB_DPLL2, AR_PHY_BB_DPLL2_OUTDIV, 1);
	this->SetPart(AR_PHY_BB_DPLL2, AR_PHY_BB_DPLL2_LOCAL_PLL, 1);
	this->SetPart(AR_PHY_BB_DPLL2, AR_PHY_BB_DPLL2_EN_NEGTRIG, 1);
	this->SetPart(AR_PHY_BB_DPLL3, AR_PHY_BB_DPLL3_PHASE_SHIFT, 6);
	this->SetPart(AR_PHY_BB_DPLL2, AR_PHY_BB_DPLL2_PLL_PWD, 0);
	this->Pause(1000);
	this->Write(AR_RTC_PLL_CONTROL, 0x142C);
	this->Pause(1100);
	this->Write(AR_RTC_SLEEP_CLK, AR_RTC_FORCE_DERIVED_CLK | AR_RTC_PCIE_RST_PWDN_EN);
}

bool Chip::Open(const PCIDEVICE *pPci)
{
	const uintptr_t uAddress = PCI::MemoryBase(pPci);
	if(!uAddress)
	{
		return false;
	}
	for(uint uPage = 0; uPage < REGISTER_PAGES; uPage++)
	{
		if(!Paging_MapRegisters(uAddress + uPage * REGISTER_PAGE))
		{
			return false;
		}
	}
	pRegisters = (volatile byte *)RegistersToPointer(uAddress);
	uMsi = 0;
	uBusSetup = this->Read(AR_WA) | AR_WA_D3_TO_L1_DISABLE | AR_WA_ASPM_TIMER_BASED_DISABLE;
	if(!this->RestartClock())
	{
		Serial->Log("Wi-Fi: the Atheros chip does not wake (%x).", this->Read(AR_RTC_STATUS));
		return false;
	}
	const uint uVersion = this->Read(AR_SREV);
	if((uVersion & AR_SREV_VERSION2) >> 12 != AR_SREV_VERSION_POSEIDON || !(uVersion & AR_SREV_REVISION2))
	{
		Serial->Log("Wi-Fi: an Atheros chip of an unknown version, %08x.", uVersion);
		return false;
	}
	this->StartPll();
	if(!this->Wake() || !Calibration::Read(this, &Card))
	{
		Serial->Log("Wi-Fi: the calibration data of the Atheros card can not be read.");
		return false;
	}
	return true;
}

bool Chip::PowerOn(void)
{
	bJoined = false;
	iNoiseFloor = NOISE_NOMINAL;
	if(!this->RestartClock())
	{
		return false;
	}
	this->StartPll();
	if(!this->Wake())
	{
		return false;
	}
	//The frames are encrypted by WifiStation, so the chip gets no keys. What is there after the start is random.
	for(uint uKey = 0; uKey < KEYS; uKey++)
	{
		for(uint uWord = 0; uWord < KEY_BYTES; uWord += 4)
		{
			this->Write(AR_KEYTABLE0 + uKey * KEY_BYTES + uWord, (uWord == 20) ? AR_KEYTABLE_TYPE_CLR : 0);
		}
	}
	return true;
}

void Chip::PowerOff(void)
{
	this->Set(AR_STA_ID1, AR_STA_ID1_PWR_SAV);
	this->Clear(AR_RTC_FORCE_WAKE, AR_RTC_FORCE_WAKE_EN);
	this->Clear(AR_RTC_RESET, AR_RTC_RESET_EN);
	this->Pause(2);
	this->Write(AR_WA, uBusSetup & ~AR_WA_D3_TO_L1_DISABLE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The part of the radio that makes the frequency.
void Chip::StartSynthesizer(void)
{
	const uint uOn = AR_PHY_65NM_CH0_RXTX2_SYNTHON_MASK;
	const uint uForce = AR_PHY_65NM_CH0_RXTX2_SYNTHOVR_MASK;
	this->Clear(AR_PHY_65NM_CH0_RXTX2, uOn | uForce);
	this->Pause(200);
	this->Clear(AR_PHY_65NM_CH0_RXTX2, uOn);
	this->Pause(1);
	this->Set(AR_PHY_65NM_CH0_RXTX2, uOn);
	this->Pause(200);
	this->SetPart(AR_PHY_65NM_CH0_SYNTH12, AR_PHY_65NM_CH0_SYNTH12_VREFMUL3, 0xF);
	this->Set(AR_PHY_65NM_CH0_RXTX2, uOn | uForce);
}

void Chip::WriteTables(void)
{
	this->WriteTable(gStartTable, gStartTableCount);
	this->StartSynthesizer();
	const uint uGains = Card.uGains >> 4;
	this->WriteTable(gReceiveGainTable, gReceiveGainTableCount);
	this->WriteTable(gSendGainTables[(uGains < SEND_GAIN_TABLES) ? uGains : 0], SEND_GAIN_WORDS);

	this->Set(AR_DIAG_SW, AR_DIAG_RX_DIS | AR_DIAG_RX_ABORT);
	this->Change(AR_PCU_MISC_MODE2, AR_ADHOC_MCAST_KEYID_ENABLE, AR_BUG_58603_FIX_ENABLE | AR_AGG_WEP_ENABLE);
	this->Change(AR_PHY_GEN_CTRL, AR_PHY_GC_GF_DETECT_EN, AR_PHY_GC_HT_EN | AR_PHY_GC_SINGLE_HT_LTF1 | AR_PHY_GC_SHORT_GI_40);
	this->Write(AR_2040_MODE, 0);
	this->Write(AR_GTXTO, 25 << __builtin_ctz(AR_GTXTO_TIMEOUT_LIMIT));
	this->Write(AR_CST, 0xF << __builtin_ctz(AR_CST_TIMEOUT_LIMIT));
	this->Write(AR_PHY_RX_CHAINMASK, 1); //The chip has one radio.
	this->Write(AR_PHY_CAL_CHAINMASK, 1);
	this->Write(AR_SELFGEN_MASK, 1);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A number as the baseband wants it: value = mantissa / 2^exponent.
static void GetSlope(uint uScaled, uint *pMantissa, uint *pExponent)
{
	const uint uHighest = 31 - (uint)__builtin_clz(uScaled);
	const uint uExponent = 14 - (uHighest - 24);
	const uint uRounded = uScaled + (1u << (24 - uExponent - 1));
	*pMantissa = uRounded >> (24 - uExponent);
	*pExponent = uExponent - 16;
}

//How the frequency of the radio and the length of the bits belong together.
void Chip::SetTiming(void)
{
	const uint uScaled = (100u << 24) / uFrequency;
	uint uMantissa;
	uint uExponent;
	GetSlope(uScaled, &uMantissa, &uExponent);
	this->SetPart(AR_PHY_TIMING3, AR_PHY_TIMING3_DSC_MAN, uMantissa);
	this->SetPart(AR_PHY_TIMING3, AR_PHY_TIMING3_DSC_EXP, uExponent);
	GetSlope(9 * uScaled / 10, &uMantissa, &uExponent); //For 802.11n with short pauses.
	this->SetPart(AR_PHY_SGI_DELTA, AR_PHY_SGI_DSC_MAN, uMantissa);
	this->SetPart(AR_PHY_SGI_DELTA, AR_PHY_SGI_DSC_EXP, uExponent);
}

//The card can disturb itself on some frequencies, its calibration data says which. This is for 1 to 11 MBit/s.
void Chip::AvoidSpursCck(void)
{
	for(uint uSpur = 0; uSpur < CALIBRATION_SPURS && Card.uSpurs[uSpur]; uSpur++)
	{
		const int iOffset = (int)(CALIBRATION_BASE + Card.uSpurs[uSpur]) - (int)uFrequency;
		if(iOffset > -10 && iOffset < 10)
		{
			this->SetPart(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_YCOK_MAX, 7);
			this->SetPart(AR_PHY_CCK_SPUR_MIT, AR_PHY_CCK_SPUR_MIT_SPUR_RSSI_THR, 0x7F);
			this->SetPart(AR_PHY_CCK_SPUR_MIT, AR_PHY_CCK_SPUR_MIT_SPUR_FILTER_TYPE, 2);
			this->SetPart(AR_PHY_CCK_SPUR_MIT, AR_PHY_CCK_SPUR_MIT_USE_CCK_SPUR_MIT, 1);
			this->SetPart(AR_PHY_CCK_SPUR_MIT, AR_PHY_CCK_SPUR_MIT_CCK_SPUR_FREQ, (uint)(iOffset * (1 << 19) / 11));
			return;
		}
	}
	this->SetPart(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_YCOK_MAX, 5);
	this->SetPart(AR_PHY_CCK_SPUR_MIT, AR_PHY_CCK_SPUR_MIT_USE_CCK_SPUR_MIT, 0);
	this->SetPart(AR_PHY_CCK_SPUR_MIT, AR_PHY_CCK_SPUR_MIT_CCK_SPUR_FREQ, 0);
}

//The same for the faster rates. The reset has turned all of these filters off.
void Chip::AvoidSpurs(void)
{
	this->AvoidSpursCck();
	for(uint uSpur = 0; uSpur < CALIBRATION_SPURS && Card.uSpurs[uSpur]; uSpur++)
	{
		const int iOffset = (int)(CALIBRATION_BASE + Card.uSpurs[uSpur]) - (int)uFrequency;
		if(iOffset <= -10 || iOffset >= 10)
		{
			continue;
		}
		this->SetPart(AR_PHY_TIMING11, AR_PHY_TIMING11_SPUR_FREQ_SD, (uint)(iOffset * 512 / 11));
		this->SetPart(AR_PHY_TIMING11, AR_PHY_TIMING11_SPUR_DELTA_PHASE, (uint)(iOffset * (1 << 18) / 5));
		this->SetPart(AR_PHY_SFCORR_EXT, AR_PHY_SFCORR_EXT_SPUR_SUBCHANNEL_SD, 0);
		this->Set(AR_PHY_TIMING11, AR_PHY_TIMING11_USE_SPUR_FILTER_IN_AGC | AR_PHY_TIMING11_USE_SPUR_FILTER_IN_SELFCOR);
		this->SetPart(AR_PHY_SPUR_REG, AR_PHY_SPUR_REG_SPUR_RSSI_THRESH, 34);
		this->Set(AR_PHY_SPUR_REG, AR_PHY_SPUR_REG_EN_VIT_SPUR_RSSI | AR_PHY_SPUR_REG_ENABLE_NF_RSSI_SPUR_MIT | AR_PHY_SPUR_REG_ENABLE_MASK_PPM);

		const uint uPart = (uint)(iOffset * 16 / 5 - (iOffset < 0 ? 1 : 0));
		this->SetPart(AR_PHY_PILOT_SPUR_MASK, AR_PHY_PILOT_SPUR_MASK_CF_PILOT_MASK_IDX_A, uPart);
		this->SetPart(AR_PHY_SPUR_MASK_A, AR_PHY_SPUR_MASK_A_CF_PUNC_MASK_IDX_A, uPart);
		this->SetPart(AR_PHY_CHAN_SPUR_MASK, AR_PHY_CHAN_SPUR_MASK_CF_CHAN_MASK_IDX_A, uPart);
		this->SetPart(AR_PHY_PILOT_SPUR_MASK, AR_PHY_PILOT_SPUR_MASK_CF_PILOT_MASK_A, 0x0C);
		this->SetPart(AR_PHY_CHAN_SPUR_MASK, AR_PHY_CHAN_SPUR_MASK_CF_CHAN_MASK_A, 0x0C);
		this->SetPart(AR_PHY_SPUR_MASK_A, AR_PHY_SPUR_MASK_A_CF_PUNC_MASK_A, 0xA0);
		this->SetPart(AR_PHY_SPUR_REG, AR_PHY_SPUR_REG_MASK_RATE_CNTL, 0xFF);
		this->Set(AR_PHY_TIMING4, AR_PHY_TIMING4_ENABLE_SPUR_FILTER | AR_PHY_TIMING4_ENABLE_SPUR_RSSI | AR_PHY_TIMING4_ENABLE_PILOT_MASK | AR_PHY_TIMING4_ENABLE_CHAN_MASK);
		return;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Whether the chip makes one of its voltages itself, or gets it from the card.
void Chip::SetRegulator(void)
{
	if(Card.uFeatures & CALIBRATION_REGULATOR)
	{
		this->Clear(AR_PHY_PMU2, AR_PHY_PMU2_PGM);
		this->WriteUntilSet(AR_PHY_PMU1, (5 << 1) | (7 << 4) | (2 << 8) | (2 << 14) | (6 << 17) | (1 << 20) | (3 << 24) | (1 << 28));
		this->WriteUntilSet(AR_PHY_PMU2, (this->Read(AR_PHY_PMU2) & ~0xFFC00000u) | (4 << 26));
		this->WriteUntilSet(AR_PHY_PMU2, this->Read(AR_PHY_PMU2) | AR_PHY_PMU2_PGM);
		return;
	}
	this->Clear(AR_PHY_PMU2, AR_PHY_PMU2_PGM);
	(void)this->Wait(AR_PHY_PMU2, AR_PHY_PMU2_PGM, 0, 1000);
	this->Set(AR_PHY_PMU1, AR_PHY_PMU1_PWD);
	(void)this->Wait(AR_PHY_PMU1, AR_PHY_PMU1_PWD, AR_PHY_PMU1_PWD, 1000);
	this->Set(AR_PHY_PMU2, AR_PHY_PMU2_PGM);
	(void)this->Wait(AR_PHY_PMU2, AR_PHY_PMU2_PGM, AR_PHY_PMU2_PGM, 1000);
}

//How this card is built.
void Chip::SetBoard(void)
{
	this->SetPart(AR_HORNET_CH0_TOP2, AR_HORNET_CH0_TOP2_XPABIASLVL, Card.uAmplifierBias);

	this->Change(AR_PHY_SWITCH_COM, 0xFFFF, Card.uAntennas & 0xFFFF);
	this->Change(AR_PHY_SWITCH_COM_2, 0xFFFFFF, Card.uAntennas2 & 0xFFFFFF);
	this->Change(AR_PHY_SWITCH_CHAIN_0, 0xFFF, Card.uAntennaChain[0] & 0xFFF);
	this->SetPart(AR_PHY_MC_GAIN_CTRL, ANT_DIV_CONTROL_ALL, Card.uAntennaSwitching & 0x3F);
	this->SetPart(AR_PHY_MC_GAIN_CTRL, AR_ANT_DIV_LNADIV, (Card.uAntennaSwitching >> 6) & 1);
	this->SetPart(AR_PHY_CCK_DETECT, AR_ANT_FAST_DIV, (Card.uAntennaSwitching >> 7) & 1);

	if(Card.uOptions & CALIBRATION_WEAK_PINS)
	{
		this->Change(AR_PHY_65NM_CH0_BIAS1, 0x00FFFFC0, 0x00B6DB40); //5 in each of the 3 bits.
		this->Change(AR_PHY_65NM_CH0_BIAS2, 0xFFFFFFE0, 0xB6DB6DA0);
		this->Change(AR_PHY_65NM_CH0_BIAS4, 0xFF800000, 0xB6800000);
	}
	this->SetRegulator();
	this->SetPart(AR_PHY_EXT_ATTEN_CTL_0, AR_PHY_EXT_ATTEN_CTL_XATTEN1_DB, Card.uAttenuation[0]);
	this->SetPart(AR_PHY_EXT_ATTEN_CTL_0, AR_PHY_EXT_ATTEN_CTL_XATTEN1_MARGIN, Card.uAttenuationMargin[0]);

	const uint uThermometer = (Card.uOptions & CALIBRATION_THERMOMETER) >> 1;
	this->SetPart(AR_PHY_65NM_CH0_RXTX4, AR_PHY_65NM_CH0_RXTX4_THERM_ON << 1, uThermometer ? 1 : 0); //The bit above it: the other one counts.
	this->SetPart(AR_PHY_65NM_CH0_RXTX4, AR_PHY_65NM_CH0_RXTX4_THERM_ON, (uThermometer == 1) ? 1 : 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static uint FourPowers(uint uHighest, uint uThird, uint uSecond, uint uLowest)
{
	return ((uHighest & 0x3F) << 24) | ((uThird & 0x3F) << 16) | ((uSecond & 0x3F) << 8) | (uLowest & 0x3F);
}

//How much power each rate gets at most, and what the chip needs to know to reach it.
void Chip::SetPower(void)
{
	byte uPowers[POWER_RATES];
	Calibration::GetPowers(&Card, uFrequency, uPowers);
	const byte *pOfdm = uPowers;
	const byte *pCck = uPowers + POWER_CCK;
	const byte *pHt20 = uPowers + POWER_HT20;
	const byte *pHt40 = uPowers + POWER_HT40;
	this->Write(0xA458, 0);
	this->Write(0xA3C0, FourPowers(pOfdm[0], pOfdm[0], pOfdm[0], pOfdm[0]));
	this->Write(0xA3C4, FourPowers(pOfdm[3], pOfdm[2], pOfdm[1], pOfdm[0]));
	this->Write(0xA3C8, FourPowers(pCck[0], pCck[0], 0, pCck[0]));
	this->Write(0xA3CC, FourPowers(pCck[3], pCck[2], pCck[1], pCck[0]));
	this->Write(0xA3E0, FourPowers(pOfdm[0], pCck[0], pOfdm[0], pCck[0]));
	this->Write(0xA3D0, FourPowers(pHt20[3], pHt20[2], pHt20[1], pHt20[0]));
	this->Write(0xA3D4, FourPowers(pHt20[7], pHt20[6], pHt20[5], pHt20[4]));
	this->Write(0xA3E4, FourPowers(pHt20[11], pHt20[10], pHt20[9], pHt20[8]));
	this->Write(0xA3E8, FourPowers(pHt40[13], pHt40[12], pHt20[13], pHt20[12]));
	this->Write(0xA3D8, FourPowers(pHt40[3], pHt40[2], pHt40[1], pHt40[0]));
	this->Write(0xA3DC, FourPowers(pHt40[7], pHt40[6], pHt40[5], pHt40[4]));
	this->Write(0xA3EC, FourPowers(pHt40[11], pHt40[10], pHt40[9], pHt40[8]));
	this->Write(AR_TPC, FourPowers(0x3F, 0x3F, pCck[0], pCck[0])); //For what the chip sends by itself.

	int iCorrection;
	int iTemperature;
	Calibration::GetMeasured(&Card, uFrequency, &iCorrection, &iTemperature);
	this->SetPart(AR_PHY_TPC_11_B0, AR_PHY_TPC_OLPC_GAIN_DELTA, (uint)iCorrection);
	this->SetPart(AR_PHY_TPC_6_B0, AR_PHY_TPC_6_ERROR_EST_MODE, 3);
	this->SetPart(AR_PHY_TPC_19, AR_PHY_TPC_19_ALPHA_THERM, (uint)(int)Card.iTemperatureSlope);
	this->SetPart(AR_PHY_TPC_18, AR_PHY_TPC_18_THERM_CAL_VALUE, (uint)iTemperature);
}

void Chip::SetFrequency(void)
{
	const uint uSteps = uFrequency * 4;
	const uint uValue = ((((uSteps / 120) << 17) | ((uSteps % 120) * 0x20000 / 120)) << 2) | (1u << 30);
	this->Write(AR_PHY_SYNTH_CONTROL, 1u << 29);
	this->SetPart(AR_PHY_65NM_CH0_SYNTH4, AR_PHY_SYNTH4_LONG_SHIFT_SELECT, 1);
	this->Write(AR_PHY_65NM_CH0_SYNTH7, uValue);
	this->Write(AR_PHY_65NM_CH0_SYNTH7, uValue | (1u << 31)); //Now.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Chip::SetMac(const byte *pMac)
{
	this->Write(AR_STA_ID0, pMac[0] | (pMac[1] << 8) | (pMac[2] << 16) | ((uint)pMac[3] << 24));
	this->Write(AR_STA_ID1, pMac[4] | (pMac[5] << 8) | AR_STA_ID1_RTS_USE_DEF | AR_STA_ID1_CRPT_MIC_ENABLE | AR_STA_ID1_KSRCH_MODE);
	this->Write(AR_BSSMSKL, 0xFFFFFFFF);
	this->Write(AR_BSSMSKU, 0xFFFF);
	this->Write(AR_DEF_ANTENNA, 1);
	this->Write(AR_ISR, 0xFFFFFFFF);
	this->SetPart(AR_RSSI_THR, AR_RSSI_THR_BM_THR, 7);
	this->SetPart(AR_RSSI_THR, AR_RSSI_BCN_WEIGHT, 8);
	this->Set(AR_HWBCNPROC1, AR_HWBCNPROC1_CRC_ENABLE | AR_HWBCNPROC1_EXCLUDE_TIM_ELM);
}

void Chip::SetQueues(void)
{
	for(uint uQueue = 0; uQueue < QUEUES; uQueue++)
	{
		this->Write(AR_DQCUMASK0 + uQueue * 4, 1u << uQueue);
	}
	//Only the first one is used. How long it waits at random before a frame, and how often it tries.
	this->Write(AR_DLCL_IFS0, 15 | (1023 << __builtin_ctz(AR_D_LCL_IFS_CWMAX)) | (2 << __builtin_ctz(AR_D_LCL_IFS_AIFS)));
	this->Write(AR_DRETRY_LIMIT0, (32 << __builtin_ctz(AR_D_RETRY_LIMIT_STA_SH)) | (32 << __builtin_ctz(AR_D_RETRY_LIMIT_STA_LG)) | 10);
	this->Write(AR_DCHNTIME0, 0);
	this->Write(AR_Q_DESC_CRCCHK, AR_Q_DESC_CRCCHK_EN);
	this->Write(AR_QMISC0, AR_Q_MISC_DCU_EARLY_TERM_REQ);
	this->Write(AR_DMISC0, AR_D_MISC_CW_BKOFF_EN | AR_D_MISC_FRAG_WAIT_EN | 2);

	//Which frames need no confirmation, by the priority in them.
	this->Write(AR_MIC_QOS_CONTROL, 0x100AA);
	this->Write(AR_MIC_QOS_SELECT, 0x3210);
	this->Write(AR_QOS_NO_ACK, 2 | (5 << __builtin_ctz(AR_QOS_NO_ACK_BIT_OFF)));
	this->Write(AR_TXOP_X, AR_TXOP_X_VAL);
	this->Write(AR_TXOP_0_3, 0xFFFFFFFF);
	this->Write(AR_TXOP_4_7, 0xFFFFFFFF);
	this->Write(AR_TXOP_8_11, 0xFFFFFFFF);
	this->Write(AR_TXOP_12_15, 0xFFFFFFFF);

	this->Write(AR_D_GBL_IFS_SLOT, SLOT_SHORT * MAC_CLOCK);
	this->SetPart(AR_TIME_OUT, AR_TIME_OUT_ACK, ACK_TIMEOUT * MAC_CLOCK);
	this->SetPart(AR_TIME_OUT, AR_TIME_OUT_CTS, CTS_TIMEOUT * MAC_CLOCK);
	this->Set(AR_STA_ID1, AR_STA_ID1_PRESERVE_SEQNUM); //WifiStation numbers the frames.
}

//How the chip reads and writes the memory.
void Chip::SetTransfers(uint uStatusRing, uint uStatusRingBytes, uint uBufferBytes)
{
	this->Change(AR_TXCFG, AR_TXCFG_DMASZ_MASK, AR_TXCFG_DMASZ_128B);
	this->Change(AR_RXCFG, AR_RXCFG_DMASZ_MASK, AR_RXCFG_DMASZ_128B);
	this->Write(AR_RXFIFO_CFG, 0x200);
	this->Write(AR_PCU_TXBUF_CTRL, AR_PCU_TXBUF_CTRL_USABLE_SIZE);
	this->Write(AR_Q_STATUS_RING_START, uStatusRing);
	this->Write(AR_Q_STATUS_RING_END, uStatusRing + uStatusRingBytes);
	this->SetPart(AR_RXBP_THRESH, AR_RXBP_THRESH_HP, 1);
	this->SetPart(AR_RXBP_THRESH, AR_RXBP_THRESH_LP, 1);
	this->Write(AR_DATABUF, uBufferBytes);
	this->Write(AR_OBS, 8);
	this->Write(AR_GTTM, AR_GTTM_IGNORE_IDLE);
	this->Write(AR_MIRT, 0);
	this->Write(AR_RIMT, 100 | (500 << __builtin_ctz(AR_RIMT_FIRST))); //Microseconds after the last frame, and at the latest after the first.
}

bool Chip::Reset(uint uChannel, const byte *pMac, uint uStatusRing, uint uStatusRingBytes, uint uBufferBytes)
{
	uFrequency = 2407 + 5 * uChannel;
	if(!this->Wake())
	{
		return false;
	}
	const bool bAll = this->Read(AR_Q_TXE) || (this->Read(AR_CR) & AR_CR_RXE);
	this->Write(AR_PHY_ACTIVE, AR_PHY_ACTIVE_DIS);
	this->ResetParts(bAll);
	if(!this->Wake())
	{
		return false;
	}
	this->StartPll();
	this->Write(AR_PHY_MODE, AR_PHY_MODE_DYNAMIC);
	this->Set(AR_GPIO_INPUT_EN_VAL, AR_GPIO_JTAG_DISABLE);

	this->WriteTables();
	this->SetPower();
	this->SetTiming();
	this->AvoidSpurs();
	this->SetBoard();
	this->SetMac(pMac);
	this->SetFrequency();
	this->SetQueues();
	this->SetTransfers(uStatusRing, uStatusRingBytes, uBufferBytes);

	const uint uDelay = (this->Read(AR_PHY_RX_DELAY) & AR_PHY_RX_DELAY_DELAY) / 10;
	this->Write(AR_PHY_ACTIVE, AR_PHY_ACTIVE_EN);
	this->Pause(uDelay + ACTIVE_TIME);
	return this->CalibrateStart();
}

void Chip::SetLink(const WIFILINK *pLink)
{
	bJoined = pLink->bJoined;
	const bool bKnown = pLink->bJoining || pLink->bJoined;
	const byte *pMac = pLink->uAddress;
	this->Write(AR_BSS_ID0, bKnown ? pMac[0] | (pMac[1] << 8) | (pMac[2] << 16) | ((uint)pMac[3] << 24) : 0);
	this->Write(AR_BSS_ID1, bKnown ? pMac[4] | (pMac[5] << 8) | ((pLink->bJoined ? pLink->uNumber & 0x3FFF : 0) << 16) : 0);
	this->Write(AR_D_GBL_IFS_SLOT, ((bKnown && !pLink->bShortSlot) ? SLOT_LONG : SLOT_SHORT) * MAC_CLOCK);

	uint uFilter = AR_RX_UCAST | AR_RX_MCAST | AR_RX_BCAST;
	uFilter |= (pLink->bJoined && !pLink->bScan) ? AR_RX_MY_BEACON : AR_RX_BEACON;
	uFilter |= pLink->uStreams ? AR_RX_BLOCK_REQUEST : 0;
	this->Write(AR_MCAST_FIL0, 0xFFFFFFFF);
	this->Write(AR_MCAST_FIL1, 0xFFFFFFFF);
	this->Write(AR_RX_FILTER, uFilter);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Chip::AddReceiveBuffer(uint uAddress, bool bUrgent)
{
	this->Write(bUrgent ? AR_HP_RXDP : AR_LP_RXDP, uAddress);
}

void Chip::StartReceiving(void)
{
	this->Write(AR_CR, 0);
	this->Clear(AR_DIAG_SW, AR_DIAG_RX_DIS | AR_DIAG_RX_ABORT);
}

void Chip::StartSending(uint uAddress)
{
	this->Write(AR_QTXDP0, uAddress);
}

//Until the chip does not use the memory anymore. What does not stop by itself is stopped by the reset after this.
void Chip::StopTransfers(void)
{
	this->Set(AR_DIAG_SW, AR_DIAG_RX_DIS | AR_DIAG_RX_ABORT);
	this->Write(AR_RX_FILTER, 0);
	this->Write(AR_CR, AR_CR_RXD);
	(void)this->Wait(AR_CR, AR_CR_RXE, 0, STOP_TIME);

	this->Write(AR_Q_TXD, AR_Q_TXD_M);
	this->Set(AR_PCU_MISC, AR_PCU_FORCE_QUIET_COLL | AR_PCU_CLEAR_VMF);
	this->Set(AR_DIAG_SW, AR_DIAG_FORCE_CH_IDLE_HIGH | AR_DIAG_FORCE_RX_CLEAR);
	this->Set(AR_D_GBL_IFS_MISC, AR_D_GBL_IFS_MISC_IGNORE_BACKOFF);
	(void)this->Wait(AR_Q_TXE, 0xFFFFFFFF, 0, STOP_TIME);
	(void)this->Wait(AR_QSTS0, AR_Q_STS_PEND_FR_CNT, 0, STOP_TIME);
	this->Clear(AR_PCU_MISC, AR_PCU_FORCE_QUIET_COLL | AR_PCU_CLEAR_VMF);
	this->Clear(AR_DIAG_SW, AR_DIAG_FORCE_CH_IDLE_HIGH | AR_DIAG_FORCE_RX_CLEAR);
	this->Clear(AR_D_GBL_IFS_MISC, AR_D_GBL_IFS_MISC_IGNORE_BACKOFF);
	this->Write(AR_Q_TXD, 0);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void Chip::ForbidInterrupts(void)
{
	this->Write(AR_INTR_PRIO_ASYNC_ENABLE, 0);
	this->Write(AR_IER, 0);
	this->Write(AR_INTR_SYNC_ENABLE, 0);
	this->Write(AR_INTR_ASYNC_ENABLE, 0);
	(void)this->Read(AR_INTR_ASYNC_ENABLE); //A write can arrive later, but not after this.
}

//Also without interrupts, for TakeInterrupt(): then the chip only notes the reasons.
void Chip::AllowInterrupts(bool bMsi)
{
	this->ForbidInterrupts();
	this->Write(AR_IMR, AR_IMR_RXOK_HP | AR_IMR_RXMINTR | AR_IMR_RXINTM | AR_IMR_TXOK | AR_IMR_TXERR);
	this->Write(AR_IMR_S0, 1);
	this->Write(AR_IMR_S1, 1);
	this->Write(AR_IMR_S2, 0);
	this->Write(AR_INTCFG, AR_INTCFG_MSI_RXINTM | AR_INTCFG_MSI_RXMINTR);
	this->Write(AR_INTR_SYNC_CAUSE, 0xFFFFFFFF);
	(void)this->Read(AR_ISR_RAC);
	uMsi = bMsi ? (this->Read(AR_PCIE_MSI) | AR_PCIE_MSI_HW_DBI_WR_EN | AR_PCIE_MSI_ENABLE) & AR_PCIE_MSI_HW_INT_PENDING_ADDR_MSI_64 : 0;

	this->Write(AR_IER, AR_IER_ENABLE);
	this->Write(AR_INTR_ASYNC_ENABLE, bMsi ? AR_INTR_MAC_IRQ : 0);
	this->Write(AR_INTR_ASYNC_MASK, bMsi ? AR_INTR_MAC_IRQ : 0);
	if(bMsi)
	{
		this->Write(AR_INTR_PRIO_ASYNC_ENABLE, AR_INTR_PRIO_TX | AR_INTR_PRIO_RXLP | AR_INTR_PRIO_RXHP);
		this->Write(AR_INTR_PRIO_ASYNC_MASK, AR_INTR_PRIO_TX | AR_INTR_PRIO_RXLP | AR_INTR_PRIO_RXHP);
		this->Write(AR_PCIE_MSI, uMsi);
	}
	this->Write(AR_INTR_SYNC_ENABLE, AR9300_INTR_SYNC_DEF_NO_HOST1_PERR);
	this->Write(AR_INTR_SYNC_MASK, bMsi ? AR9300_INTR_SYNC_DEF_NO_HOST1_PERR : 0);
}

uint Chip::TakeInterrupt(void)
{
	uint uReasons = 0;
	const uint uMac = this->Read(AR_ISR_RAC); //Reading it takes the reasons away.
	if(uMac && uMac != 0xFFFFFFFF)
	{
		uReasons |= CHIP_WORK;
	}
	const uint uBus = this->Read(AR_INTR_SYNC_CAUSE) & AR9300_INTR_SYNC_DEF_NO_HOST1_PERR;
	if(uBus)
	{
		if(uBus & AR9300_INTR_SYNC_RADM_CPL_TIMEOUT)
		{
			this->Write(AR_RC, AR_RC_HOSTIF);
			this->Write(AR_RC, 0);
			uReasons |= CHIP_FAILED;
		}
		this->Write(AR_INTR_SYNC_CAUSE, uBus);
		(void)this->Read(AR_INTR_SYNC_CAUSE);
	}
	if(uMsi)
	{
		this->Write(AR_PCIE_MSI, uMsi); //Allows the next one.
	}
	return uReasons;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int SignExtend(uint uValue, uint uBits)
{
	return (int)(uValue << (32 - uBits)) >> (32 - uBits);
}

static int Absolute(int iValue)
{
	return (iValue < 0) ? -iValue : iValue;
}

static int Clamp(int iValue, int iLimit)
{
	return (iValue > iLimit) ? iLimit : (iValue < -iLimit) ? -iLimit : iValue;
}

//The length of a vector, nearly.
static int Length(int iX, int iY)
{
	const int iLong = (Absolute(iX) > Absolute(iY)) ? Absolute(iX) : Absolute(iY);
	const int iShort = Absolute(iX) + Absolute(iY) - iLong;
	return iLong - iLong / 32 + iShort / 8 + iShort / 4;
}

//The two halves of the signal, I and Q, are never exactly as strong as each other and a quarter apart. The chip has sent something to itself and measured that, with two
//	gains and two delays. This separates the error of the sender from that of the receiver. False if the numbers make no sense.
bool Chip::ReadSendingError(uint uGain, int *pMagnitude, int *pPhase)
{
	uint uRaw[6];
	for(uint uPart = 0; uPart < 3; uPart++)
	{
		const uint uFrom = AR_PHY_CHAN_INFO_TAB_0 + 4 * (3 * uGain + uPart);
		this->Clear(AR_PHY_CHAN_INFO_MEMORY, AR_PHY_CHAN_INFO_TAB_S2_READ);
		uRaw[uPart * 2] = this->Read(uFrom);
		this->Set(AR_PHY_CHAN_INFO_MEMORY, AR_PHY_CHAN_INFO_TAB_S2_READ);
		uRaw[uPart * 2 + 1] = this->Read(uFrom) & 0xFFFF;
	}
	//Four measurements with 12 bits for each number: I - Q, I + Q, and what they have in common.
	int iMagnitudes[4];
	int iPhases[4];
	for(uint uMeasured = 0; uMeasured < 4; uMeasured++)
	{
		int iNumbers[3];
		for(uint uNumber = 0; uNumber < 3; uNumber++)
		{
			const uint uBit = 12 * (3 * uMeasured + uNumber);	//Each pair of words has 48 bits.
			const uint uPair = uBit / 48;
			const ui64 uBits = ((ui64)uRaw[uPair * 2 + 1] << 32) | uRaw[uPair * 2];
			iNumbers[uNumber] = (int)((uBits >> (uBit % 48)) & 0xFFF);
		}
		const int iSum = iNumbers[1];
		const int iDifference = SignExtend((uint)iNumbers[0], 12);
		const int iCommon = SignExtend((uint)iNumbers[2], 12);
		if(iSum == 0 || iSum <= iDifference || iSum <= iCommon || (uMeasured == 0 && (iSum <= 1024 || iSum > 2047)))
		{
			return false;
		}
		iMagnitudes[uMeasured] = iDifference * IQ_SCALE / iSum;
		iPhases[uMeasured] = iCommon * IQ_SCALE / iSum;
	}
	int iSin1 = (iMagnitudes[0] - iMagnitudes[1]) * 256 / IQ_DELAY;
	int iCos1 = (iPhases[1] - iPhases[0]) * 256 / IQ_DELAY;
	int iSin2 = (iMagnitudes[2] - iMagnitudes[3]) * 256 / IQ_DELAY;
	int iCos2 = (iPhases[3] - iPhases[2]) * 256 / IQ_DELAY;
	const int iLength1 = Length(iCos1, iSin1);
	const int iLength2 = Length(iCos2, iSin2);
	if(!iLength1 || !iLength2)
	{
		return false;
	}
	iSin1 = (int)((si64)iSin1 * IQ_SCALE / iLength1);
	iCos1 = (int)((si64)iCos1 * IQ_SCALE / iLength1);
	iSin2 = (int)((si64)iSin2 * IQ_SCALE / iLength2);
	iCos2 = (int)((si64)iCos2 * IQ_SCALE / iLength2);

	const si64 iX = iCos1 - iCos2;
	const si64 iY = iSin1 - iSin2;
	const si64 iSquare = iX * iX / IQ_SCALE + iY * iY / IQ_SCALE;
	if(!iSquare)
	{
		return false;
	}
	const si64 iMagnitude = (iX * (iMagnitudes[0] - iMagnitudes[2]) + iY * (iPhases[0] - iPhases[2])) / iSquare;
	const si64 iPhase = (iY * (iMagnitudes[2] - iMagnitudes[0]) + iX * (iPhases[0] - iPhases[2])) / iSquare;
	if(iMagnitude == IQ_SCALE)
	{
		return false;
	}
	*pMagnitude = Clamp((int)(iMagnitude * IQ_SCALE / (IQ_SCALE - iMagnitude) * 128 / IQ_SCALE), 63);
	*pPhase = Clamp((int)(-iPhase * 256 / IQ_SCALE), 63);
	return true;
}

//Replaces the value that is the furthest from the others by their average, if they are far apart.
static void RemoveOutlier(int *pValues, int *pOthers, uint uCount, int iMaxDistance)
{
	uint uLowest = 0;
	uint uHighest = 0;
	int iSum = 0;
	int iOtherSum = 0;
	for(uint uIndex = 0; uIndex < uCount; uIndex++)
	{
		iSum += pValues[uIndex];
		iOtherSum += pOthers[uIndex];
		uLowest = (pValues[uIndex] < pValues[uLowest]) ? uIndex : uLowest;
		uHighest = (pValues[uIndex] > pValues[uHighest]) ? uIndex : uHighest;
	}
	if(uCount < 3 || pValues[uHighest] - pValues[uLowest] <= iMaxDistance)
	{
		return;
	}
	const int iAverage = iSum / (int)uCount;
	const uint uWrong = (pValues[uHighest] - iAverage > iAverage - pValues[uLowest]) ? uHighest : uLowest;
	pValues[uWrong] = (iSum - pValues[uWrong]) / (int)(uCount - 1);
	pOthers[uWrong] = (iOtherSum - pOthers[uWrong]) / (int)(uCount - 1);
}

//Lets the chip correct its error at each gain of the sender.
bool Chip::CorrectSending(void)
{
	int iMagnitudes[CHIP_IQ_GAINS];
	int iPhases[CHIP_IQ_GAINS];
	uint uGains = this->GetPart(AR_PHY_TX_IQCAL_STATUS_B0, AR_PHY_CALIBRATED_GAINS_0);
	uGains = (uGains < CHIP_IQ_GAINS) ? uGains : CHIP_IQ_GAINS;
	for(uint uGain = 0; uGain < uGains; uGain++)
	{
		if((this->Read(AR_PHY_TX_IQCAL_STATUS_B0) & AR_PHY_TX_IQCAL_STATUS_FAILED) || !this->ReadSendingError(uGain, &iMagnitudes[uGain], &iPhases[uGain]))
		{
			return false;
		}
	}
	RemoveOutlier(iMagnitudes, iPhases, uGains, IQ_MAX_MAGNITUDE);
	RemoveOutlier(iPhases, iMagnitudes, uGains, IQ_MAX_PHASE);
	for(uint uGain = 0; uGain < uGains; uGain++)
	{
		const uint uMask = (uGain % 2) ? AR_PHY_TX_IQCAL_CORR_COEFF_01_COEFF_TABLE : AR_PHY_TX_IQCAL_CORR_COEFF_00_COEFF_TABLE;
		this->SetPart(AR_PHY_TX_IQCAL_CORR_COEFF_01_B0_POSEIDON + 4 * (uGain / 2), uMask, (((uint)iMagnitudes[uGain] & 0x7F) << 7) | ((uint)iPhases[uGain] & 0x7F));
	}
	this->Set(AR_PHY_TX_IQCAL_CONTROL_3, AR_PHY_TX_IQCAL_CONTROL_3_IQCORR_EN);
	this->Set(AR_PHY_RX_IQCAL_CORR_B0, AR_PHY_RX_IQCAL_CORR_B0_LOOPBACK_IQCORR_EN);
	return uGains != 0;
}

//The same for the receiver, from what came in on the channel.
void Chip::CorrectReceiving(void)
{
	const uint uI = this->Read(AR_PHY_CAL_MEAS_0);
	const uint uQ = this->Read(AR_PHY_CAL_MEAS_1);
	const int iCommon = (int)this->Read(AR_PHY_CAL_MEAS_2);
	const uint uBoth = (uI / 2 + uQ / 2) / 256;
	const uint uPart = uQ / 64;
	if(uBoth && uPart)
	{
		const uint uCommon = (iCommon < 0) ? 0u - (uint)iCommon : (uint)iCommon;
		const uint uPhase = uCommon / uBoth;
		const int iPhase = (uPhase < 63) ? (int)uPhase : 63;
		const uint uRatio = uI / uPart;
		this->SetPart(AR_PHY_RX_IQCAL_CORR_B0, AR_PHY_RX_IQCAL_CORR_IQCORR_Q_I_COFF, (uint)((iCommon < 0) ? iPhase : -iPhase));
		this->SetPart(AR_PHY_RX_IQCAL_CORR_B0, AR_PHY_RX_IQCAL_CORR_IQCORR_Q_Q_COFF, (uint)Clamp((int)((uRatio < 1000) ? uRatio : 1000) - 64, 63));
	}
	this->Set(AR_PHY_RX_IQCAL_CORR_B0, AR_PHY_RX_IQCAL_CORR_IQCORR_ENABLE);
}

//The first calibration on a channel. False if it does not end: then the radio does not work.
bool Chip::CalibrateStart(void)
{
	this->Set(AR_PHY_CL_CAL_CTL, AR_PHY_CL_CAL_ENABLE);
	this->SetPart(AR_PHY_TX_IQCAL_CONTROL_1, AR_PHY_TX_IQCAL_CONTROL_1_IQCORR_I_Q_COFF_DELPT, IQ_DELAY);
	this->Set(AR_PHY_TX_IQCAL_CONTROL_0, AR_PHY_TX_IQCAL_CONTROL_0_ENABLE_TXIQ_CAL);
	this->Set(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_CAL);
	if(!this->Wait(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_CAL, 0, CALIBRATE_TIME))
	{
		Serial->Log("Wi-Fi: the calibration at %u MHz does not end.", uFrequency);
		return false;
	}
	(void)this->CorrectSending(); //Without it, the fastest rates have more errors.
	this->LoadNoiseFloor();
	this->MeasureNoiseFloor();

	//Goes on by itself while frames come, see Calibrate().
	this->SetPart(AR_PHY_TIMING4, AR_PHY_TIMING4_IQCAL_LOG_COUNT_MAX, IQ_LOG_SAMPLES);
	this->Write(AR_PHY_CALMODE, AR_PHY_CALMODE_IQ);
	this->Set(AR_PHY_TIMING4, AR_PHY_TIMING4_DO_CAL);
	bMeasuringIq = true;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Both registers have half dB.
void Chip::WriteNoiseLimit(int iLimit)
{
	const uint uValue = ((uint)iLimit << 1) & 0x1FF;
	this->Change(AR_PHY_CCA_0, 0x1FF, uValue);
	this->Change(AR_PHY_EXT_CCA, 0x1FF, uValue);
}

//Tells the baseband how strong the noise is: what is not stronger is no frame.
void Chip::LoadNoiseFloor(void)
{
	this->WriteNoiseLimit(iNoiseFloor);
	this->Clear(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_ENABLE_NF);
	this->Clear(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_NO_UPDATE_NF);
	this->Set(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_NF);
	(void)this->Wait(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_NF, 0, NOISE_TIME);
	this->WriteNoiseLimit(NOISE_LIMIT);
}

void Chip::MeasureNoiseFloor(void)
{
	this->Set(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_ENABLE_NF);
	this->Set(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_NO_UPDATE_NF);
	this->Set(AR_PHY_AGC_CONTROL, AR_PHY_AGC_CONTROL_NF);
	bMeasuringNoise = true;
	uNextNoise = GetTickCount() + NOISE_WAIT;
}

void Chip::Calibrate(uint uNow)
{
	if(bMeasuringIq && !(this->Read(AR_PHY_TIMING4) & AR_PHY_TIMING4_DO_CAL))
	{
		bMeasuringIq = false;
		this->CorrectReceiving();
	}
	if((int)(uNow - uNextNoise) < 0)
	{
		return;
	}
	if(!bMeasuringNoise)
	{
		this->MeasureNoiseFloor();
		return;
	}
	if(this->Read(AR_PHY_AGC_CONTROL) & AR_PHY_AGC_CONTROL_NF)
	{
		uNextNoise = uNow + NOISE_WAIT; //It waits for a quiet moment.
		return;
	}
	const int iMeasured = SignExtend(this->GetPart(AR_PHY_CCA_0, AR_PHY_MINCCA_PWR), 9);
	const int iFloor = (iMeasured > NOISE_MAX) ? NOISE_MAX : (iMeasured < NOISE_MIN) ? NOISE_NOMINAL : iMeasured;
	bMeasuringNoise = false;
	uNextNoise = uNow + NOISE_MEASURE;
	if(iFloor != iNoiseFloor)
	{
		iNoiseFloor = iFloor;
		this->LoadNoiseFloor();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
