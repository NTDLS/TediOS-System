////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_WIFI_CPP_
#define _API_WIFI_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of Wifi.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../STDLib.H"
#include "../../String.H"
#include "../../sprintf.H"
#include "Keyboard.h"
#include "Time.h"
#include "Wifi.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Wifi::GetStatus(WIFISTATUS *pOut)
{
	return SysCall(SYS_WIFI_GETSTATUS, (uintptr_t)pOut) != 0;
}

bool Wifi::Search(void)
{
	return SysCall(SYS_WIFI_SEARCH) != 0;
}

uint Wifi::List(WIFINETWORK *pOut, uint uMaxCount)
{
	return SysCall(SYS_WIFI_LIST, (uintptr_t)pOut, uMaxCount);
}

bool Wifi::Connect(const char *sName, const char *sPassword, bool bSave)
{
	WIFICONNECT Request;
	if(!sName[0] || strlen(sName) > WIFI_MAX_NAME || (sPassword[0] && !Wifi::IsPassword(sPassword)))
	{
		return false;
	}
	memset(&Request, 0, sizeof(Request));
	strcpy(Request.sName, sName);
	strcpy(Request.sPassword, sPassword);
	Request.bSave = bSave;
	const bool bResult = SysCall(SYS_WIFI_CONNECT, (uintptr_t)&Request) != 0;
	memset(&Request, 0, sizeof(Request)); //The password is not left on the stack.
	return bResult;
}

bool Wifi::Disconnect(void)
{
	return SysCall(SYS_WIFI_DISCONNECT) != 0;
}

bool Wifi::Forget(const char *sName)
{
	return SysCall(SYS_WIFI_FORGET, (uintptr_t)sName) != 0;
}

bool Wifi::WaitForConnection(uint uTimeout, WIFISTATUS *pOut)
{
	const uint uStart = GetTickCount();
	while(Wifi::GetStatus(pOut) && pOut->uState != WIFI_CONNECTED && pOut->uState != WIFI_FAILED && pOut->uState != WIFI_IDLE)
	{
		if(GetTickCount() - uStart >= uTimeout || Keyboard::KillCommand())
		{
			break;
		}
		Sleep(100);
	}
	return pOut->uState == WIFI_CONNECTED;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Wifi::IsPassword(const char *sPassword)
{
	const uint uLength = strlen(sPassword);
	if(uLength != WIFI_MAX_PASSWORD)
	{
		return uLength >= 8 && uLength < WIFI_MAX_PASSWORD;
	}
	for(uint uDigit = 0; uDigit < uLength; uDigit++)
	{
		if(!isxdigit(sPassword[uDigit]))
		{
			return false;
		}
	}
	return true;
}

//Why there is no connection. "" if nothing went wrong.
static const char *ErrorText(uint uError)
{
	switch(uError)
	{
		case WIFIERROR_NOT_FOUND:	return "It is not there now.";
		case WIFIERROR_SECURITY:	return "It needs a password, or a kind of security that TightOS does not have.";
		case WIFIERROR_NO_ANSWER:	return "It does not answer. The signal may be too weak.";
		case WIFIERROR_REFUSED:		return "It has refused this system.";
		case WIFIERROR_KEY:			return "The password is wrong.";
		case WIFIERROR_LOST:		return "The connection was lost.";
		case WIFIERROR_ADAPTER:		return "The adapter does not work.";
	}
	return "";
}

void Wifi::DescribeStatus(const WIFISTATUS *pStatus, char *sOut, uint uBytes)
{
	const char *sName = pStatus->sName;
	const char *sError = ErrorText(pStatus->uError);
	switch(pStatus->uState)
	{
		case WIFI_CONNECTED:
			snprintf(sOut, uBytes, "Connected to %s.", sName);
			break;
		case WIFI_JOINING:
		case WIFI_SECURING:
			snprintf(sOut, uBytes, "Connecting to %s...", sName);
			break;
		case WIFI_SEARCHING:
			snprintf(sOut, uBytes, sError[0] ? "Trying to connect to %s. %s" : "Looking for %s... %s", sName, sError);
			break;
		case WIFI_FAILED:
			snprintf(sOut, uBytes, sName[0] ? "No connection to %s. %s" : "%s%s", sName, sError);
			break;
		default:
			snprintf(sOut, uBytes, pStatus->bSearch ? "Looking for networks..." : "Not connected.");
	}
}

const char *Wifi::SecurityText(uint uSecurity)
{
	return (uSecurity == WIFISECURITY_OPEN) ? "None" : (uSecurity == WIFISECURITY_WPA2) ? "WPA2" : "Other";
}

const char *Wifi::SignalText(int iSignal)
{
	return (iSignal >= -55) ? "Very good" : (iSignal >= -67) ? "Good" : (iSignal >= -77) ? "Fair" : "Weak";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
