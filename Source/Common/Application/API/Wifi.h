////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_WIFI_H_
#define _API_WIFI_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Wi-Fi: which networks there are, and the connection to one of them. The addresses and everything else are the same as with a cable, see Network.h.
    None of these waits, except WaitForConnection(): GetStatus() tells what became of it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIFI_TEXT_SIZE	160		//For DescribeStatus().

namespace Wifi {
	bool GetStatus(WIFISTATUS *pOut);		//False if there is no adapter for Wi-Fi.
	bool Search(void);						//Looks for all networks, which takes about 3 seconds. A connection stays.
	uint List(WIFINETWORK *pOut, uint uMaxCount);	//What was found, the strongest first. Returns how many there are, also those that did not fit.

	//sPassword is "" for an open network, or for one that is saved. With bSave, the system joins it by itself from now on, once it has worked. False if the
	//	password can not be one, see IsPassword(), or there is no adapter.
	bool Connect(const char *sName, const char *sPassword, bool bSave = true);
	bool Disconnect(void);					//Until the next start, the system joins no network by itself.
	bool Forget(const char *sName);			//The saved password. False if there was none.
	bool WaitForConnection(uint uTimeout, WIFISTATUS *pOut);	//Also returns when it has failed. True if there is a connection. CTRL+C stops it.

	bool IsPassword(const char *sPassword);	//8 to 63 characters, or 64 hex digits.
	void DescribeStatus(const WIFISTATUS *pStatus, char *sOut, uint uBytes);	//A sentence for people: "Connected to Home."
	const char *SecurityText(uint uSecurity);	//"WPA2"
	const char *SignalText(int iSignal);	//"Good"
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
