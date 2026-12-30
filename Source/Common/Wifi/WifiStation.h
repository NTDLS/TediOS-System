////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFISTATION_H_
#define _WIFISTATION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The part of Wi-Fi that is the same for every adapter: finds the networks, joins one, agrees on the keys with its access point, and turns the frames of
        Ethernet into those of Wi-Fi and back. The adapter only sends and receives frames, see WIFIRADIO. Nothing here is of the kernel, so that it can be
        tested without an adapter.

    How a connection starts, with the names of IEEE 802.11:
        1. Search: the radio listens on one channel after the other. Access points say about 10 times a second who they are ("beacon"), and answer the question who is
            there ("probe request"). On the channels that radar uses, nobody may ask.
        2. Authentication: one frame each way. It is a formality.
        3. Association: this system says what it can do, and the access point gives it a number.
        4. Keys: four messages ("4-way handshake") prove that both know the password, without sending it, and make the keys of this connection.
            After that, every frame with data is encrypted. The key for frames to everybody comes from the access point, which changes it from time to time.

    It can use networks with WPA2 and a password (AES), and open ones, with the speeds of 802.11a and 802.11g: up to 54 MBit/s.
    Not yet: the higher speeds of 802.11n and later, WPA3, networks that want a user name, and frames in several parts.

    Nothing here has a lock: only one thread at a time can call the functions. WIFIRADIO is called by Input(), Work() and Send().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../SysCall.H"

#include "WifiCrypto.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIFI_MAX_FRAME		2400	//Of 802.11, the largest that is received.
#define WIFI_MAX_FOUND		96		//Access points.
#define WIFI_MAX_RATES		16
#define WIFI_NO_WORK		0xFFFFFFFFu

//What the adapter has to be ready for.
typedef struct _tag_Wifi_Link {
	bool bScan;					//Beacons of all access points are wanted.
	bool bJoining;				//The access point below answers now.
	bool bJoined;				//It has given this system a number.
	byte uAddress[6];			//Of the access point.
	uint uChannel;				//Its channel.
	uint uNumber;
	uint uBeaconTime;			//Between two beacons, in units of 1.024 ms.
	uint uBasicRates;			//Those that all stations of the network know. Bits of WifiStation::RateBit().
	bool bShortPreamble;
	bool bShortSlot;
	bool bProtect;				//There are old devices with only 11 MBit/s: they must be told before a faster frame.
	int iSignal;
} WIFILINK;

//What the adapter says about a frame.
typedef struct _tag_Wifi_Received {
	int iSignal;				//In dBm: -30 is very strong, -90 hardly there. 0 if it is not known.
	uint uChannel;				//Where the radio was. 0 if it is not known.
} WIFIRECEIVED;

//The adapter. Rates are in units of 500 kBit/s, as they are in the frames.
typedef struct _tag_Wifi_Radio {
	void *pContext;
	const byte *pChannels;		//That it can use.
	uint uChannels;
	bool (*SetChannel)(void *pContext, uint uChannel);
	bool (*SetLink)(void *pContext, const WIFILINK *pLink);
	bool (*Send)(void *pContext, const byte *pFrame, uint uBytes, uint uRate);
	void (*Deliver)(void *pContext, const byte *pFrame, uint uBytes);	//A frame of Ethernet for the network stack.
	void (*Random)(void *pContext, void *pOut, uint uBytes);
	void (*Log)(void *pContext, const char *sText);
} WIFIRADIO;

//An access point.
typedef struct _tag_Wifi_Found {
	byte uAddress[6];
	byte uName[WIFI_MAX_NAME];
	uint uNameBytes;			//0 if it does not say its name.
	uint uChannel;
	int iSignal;
	uint uSecurity;				//WIFISECURITY_*
	uint uSeen;					//When, in milliseconds.
	uint uFailures;				//How often it did not let us in.
	uint uBeaconTime;
	ushort uAbilities;
	byte uRates[WIFI_MAX_RATES];	//With 0x80 for those that everybody must know.
	uint uRateCount;
	bool bProtect;
	byte uSecurityText[64];		//Its RSN element, to compare it with what comes with the keys.
	uint uSecurityBytes;
} WIFIFOUND;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class WifiStation {
public:
	void Initialize(const WIFIRADIO *pRadio, const byte *pAddress);

	//uNow is always the time in milliseconds.

	//Looks for all networks. The connection stays, it only stops for moments.
	void Search(void);
	//Joins this network as soon as it is there, and again when it was lost. pKey has WIFI_KEY_BYTES, NULL for an open network.
	void Connect(const byte *pName, uint uNameBytes, const byte *pKey, uint uNow);
	void Disconnect(uint uNow);

	//A frame of 802.11 without its checksum. It is changed.
	void Input(byte *pFrame, uint uBytes, const WIFIRECEIVED *pReceived, uint uNow);
	//Does what is due. Returns in how many milliseconds it wants to be called again, at the latest.
	uint Work(uint uNow);
	//A frame of Ethernet from the network stack. False if there is no connection.
	bool Send(const byte *pFrame, uint uBytes);

	bool IsConnected(void) const { return this->uState == WIFI_CONNECTED; }
	void GetStatus(WIFISTATUS *pOut) const;
	uint List(WIFINETWORK *pOut, uint uMaxCount, uint uNow) const;	//Each network once, the strongest first. Returns how many there are.

	static uint RateBit(uint uRate);	//The bit of a rate, from 1 MBit/s on. 0 if there is none.

private:
	WIFIRADIO Radio;
	byte uAddress[6];
	uint uState;				//WIFI_*
	uint uError;				//WIFIERROR_*
	WIFILINK Link;
	uint uChannel;				//Where the radio is.
	uint uNow;
	ushort uSequence;

	//What is wanted.
	bool bWanted;
	byte uName[WIFI_MAX_NAME];
	uint uNameBytes;
	bool bKey;
	byte uKey[WIFI_KEY_BYTES];
	uint uAttempts;				//Since the last connection.
	uint uKeyFailures;
	uint uNextSearch;

	//The search.
	bool bSearch;
	bool bSearchAgain;
	uint uSearchAt;				//Which channel, WIFIRADIO::uChannels at the end.
	uint uSearchTime;			//When it goes on.
	uint uSearchDone;			//When the last one ended.
	bool bAway;					//From the channel of the connection.
	bool bLeaving;				//The access point was told that this system sleeps. That needs a moment.
	uint uAwayCount;
	WIFIFOUND Found[WIFI_MAX_FOUND];
	uint uFound;

	//The access point.
	WIFIFOUND Access;
	bool bAuthenticated;
	uint uTries;
	uint uStepTime;				//When the last frame of this step was sent.
	uint uStepStart;
	uint uBeacon;				//When it was heard last.
	uint uAsked;
	uint uSent;					//When something was sent to it last.
	int iSignal;
	uint uRate;
	ushort uLastSequence;

	//The keys.
	bool bPairKey;				//Everything is encrypted.
	AESKEY PairKey;
	ui64 uPairSent;
	ui64 uPairReceived[17];		//For each kind of traffic, the last one is for frames without a kind.
	bool bGroupKey[4];
	AESKEY GroupKeys[4];
	byte uGroupBytes[4][16];
	ui64 uGroupReceived[4];
	byte uOwnNonce[32];
	byte uOtherNonce[32];
	byte uConfirmKey[16];		//KCK, KEK and TK: the three parts of the PTK.
	byte uWrapKey[16];
	byte uDataKey[16];
	bool bDerived;				//These three are there.
	bool bInstalled;			//And used.
	bool bReplayed;				//There was a message with a valid MIC, uReplay is its number.
	ui64 uReplay;

	byte uOut[WIFI_MAX_FRAME];

	void Log(const char *sFormat, ...);
	void NameText(char *sOut, uint uBytes, const byte *pName, uint uNameBytes) const;
	bool ChangeLink(void);
	bool GoToChannel(uint uNewChannel);
	uint LowRate(void) const;
	uint ChooseRate(void) const;

	byte *StartFrame(byte uType, const byte *pTo, const byte *pFrom, const byte *pAccess);
	bool SendManagement(const byte *pEnd);
	void SendProbe(const byte *pName, uint uNameBytes);
	void SendAuthentication(void);
	void SendAssociation(void);
	void SendGoodbye(const byte *pAccess, uint uReason);
	void SendNull(bool bSleep);
	bool SendData(const byte *pTo, const byte *pFrom, ushort uType, const byte *pData, uint uBytes, bool bEncrypt, uint uRate);

	WIFIFOUND *FindAccess(const byte *pAddress);
	WIFIFOUND *AddAccess(const byte *pAddress);
	void ReadBeacon(const byte *pFrame, uint uBytes, const WIFIRECEIVED *pReceived);
	void StartSearch(void);
	uint WorkSearch(void);
	void EndSearch(void);
	void ComeBack(void);

	WIFIFOUND *BestAccess(void);
	void TryNext(void);
	void Join(const WIFIFOUND *pAccess);
	void Fail(uint uWhy, const char *sWhy);
	void Drop(void);
	uint WorkJoin(void);
	uint WorkConnected(void);
	void ReadAuthentication(const byte *pFrame, uint uBytes);
	void ReadAssociation(const byte *pFrame, uint uBytes);
	void ReadGoodbye(const byte *pFrame, uint uBytes);
	void Complete(void);

	void ForgetKeys(void);
	bool ReceiveData(byte *pFrame, uint uBytes);
	bool OpenFrame(byte *pFrame, uint uHeader, uint *pBytes, bool bGroup);
	void ReadKeyMessage(const byte *pData, uint uBytes, bool bEncrypted);
	void ReadFirstKey(const byte *pData, bool bEncrypted);
	void ReadThirdKey(const byte *pData, uint uKeyData, bool bEncrypted);
	void ReadGroupKey(const byte *pData, uint uKeyData, bool bEncrypted);
	bool UseGroupKey(const byte *pData, uint uKeyData, bool bCheckSecurity);
	bool SendKeyMessage(const byte *pReplay, uint uInfo, const byte *pNonce, const byte *pKeyData, uint uKeyData, bool bEncrypt);
	bool CheckMic(const byte *pData, uint uBytes) const;

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
