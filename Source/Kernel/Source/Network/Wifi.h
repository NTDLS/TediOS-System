////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFI_H_
#define _WIFI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Wi-Fi in the kernel: what is between a wireless adapter, WifiStation and the rest of the system.

    An adapter is used like one with a cable, see NetDevice.h, and the connection to an access point is its cable: Network::SetLink(). So the network stack
        knows nothing of Wi-Fi.

    A thread does everything that has to do with the adapter: it starts it, takes its frames, looks for networks and joins them. The drivers of USB can wait in it as
        long as they need. Everybody else only leaves something for it:
        - The network stack puts its frames into a ring, and takes those that came out of another one. It never waits for the adapter.
        - The system calls SYS_WIFI_* say what is wanted. They return at once, GetStatus() tells what became of it.

    The networks that the system has joined are kept in System\Wifi.yaml, see SavedNetworks.h. It joins them by itself.
    There can be several adapters, but only one is used: the one that came last. So one that is plugged in takes over from the one inside of the PC, until it is gone.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/Types.H"
#include "../../../Common/SysCall.H"
#include "../../../Common/Wifi/WifiStation.h"
#include "NetDevice.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIFI_ADAPTER_BROKEN		0xFFFFFFFFu		//From WIFIDEVICE::Work().

//What a driver gives to Wifi::Add(). All functions are called by the thread, and can wait.
typedef struct _tag_Wifi_Device {
	NETDEVICE *pNetwork;		//With its name and address. Wifi::Add() fills in the rest.
	void *pContext;				//For the functions.
	const byte *pChannels;
	uint uChannels;
	WIFIHT Ht;				//What it can of 802.11n, all 0 if nothing.
	bool (*Start)(void *pContext);	//Makes it ready for the others. Also after it broke: then from the beginning.
	void (*Stop)(void *pContext);	//Before the next Start(), and at the end.
	uint (*Work)(void *pContext, uint uNow);	//Gives the received frames to Wifi::Input(), and does what is due. Returns in how many milliseconds it wants
								//	to be called again, at the latest, or WIFI_ADAPTER_BROKEN.
	bool (*HasRoom)(void *pContext);	//For one more frame.
	bool (*SetChannel)(void *pContext, uint uChannel);	//These are for WIFIRADIO.
	bool (*SetLink)(void *pContext, const WIFILINK *pLink);
	bool (*Send)(void *pContext, const byte *pFrame, uint uBytes, uint uRate);
} WIFIDEVICE;

namespace Wifi {
	void Initialize(void);

	//For the drivers.
	bool Add(const WIFIDEVICE *pDevice);	//In StartDriver(), as the last thing. With false, there are too many adapters, or not enough memory: this one never connects.
	void Remove(NETDEVICE *pNetwork);	//The adapter is gone, or Add() returned false. After this, none of its functions is called anymore.
	void Wake(void);					//There is work. Also in an interrupt, and with any lock.
	void Input(byte *pFrame, uint uBytes, const WIFIRECEIVED *pReceived);	//A frame of 802.11 without its checksum. Only in WIFIDEVICE::Work(). It is changed.

	//For the system calls. False if there is no adapter.
	bool GetStatus(WIFISTATUS *pOut);
	bool Search(void);
	uint List(WIFINETWORK *pOut, uint uMaxCount);
	bool Connect(const WIFICONNECT *pIn);
	bool Disconnect(void);
	bool Forget(const char *sName);		//Also without an adapter. False if it was not saved.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
