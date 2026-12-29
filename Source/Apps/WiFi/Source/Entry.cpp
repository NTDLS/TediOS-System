////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIFI_ENTRY_CPP_
#define _WIFI_ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Wi-Fi in the console. Wireless does the same with forms.

        WIFI                        Displays the connection.
        WIFI LIST                   Looks for the networks that are there.
        WIFI CONNECT name           Connects to one of them. It asks for the password, unless it is saved: in the command line, everybody could read it.
        WIFI DISCONNECT
        WIFI FORGET name            Removes the saved password.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Utf8.H"
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_NETWORKS		64
#define SEARCH_TIME			8000	//Milliseconds. In the first seconds after it was plugged in, the adapter still starts.
#define CONNECT_TIME		30000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The adapter, or false after saying that there is none.
static bool GetStatus(WIFISTATUS *pOut)
{
	if(Wifi::GetStatus(pOut))
	{
		return true;
	}
	printf("There is no adapter for Wi-Fi.\n");
	return false;
}

static int Show(void)
{
	WIFISTATUS Status;
	if(!GetStatus(&Status))
	{
		return 1;
	}
	char sText[WIFI_TEXT_SIZE];
	Wifi::DescribeStatus(&Status, sText, sizeof(sText));
	printf("\n%s\n   %s\n", Status.sCard, sText);
	if(Status.uState != WIFI_CONNECTED)
	{
		return 0;
	}
	const byte *pAddress = Status.uAddress;
	printf("   Access point  . . : %02X-%02X-%02X-%02X-%02X-%02X\n", pAddress[0], pAddress[1], pAddress[2], pAddress[3], pAddress[4], pAddress[5]);
	printf("   Channel . . . . . : %u, %s GHz\n", Status.uChannel, (Status.uChannel <= 14) ? "2.4" : "5");
	printf("   Signal  . . . . . : %d dBm, %s\n", Status.iSignal, Wifi::SignalText(Status.iSignal));
	printf("   Speed . . . . . . : %u MBit/s\n", Status.uSpeed / 1000);
	printf("   Security  . . . . : %s\n", Wifi::SecurityText(Status.uSecurity));
	return 0;
}

static int List(void)
{
	WIFISTATUS Status;
	if(!GetStatus(&Status))
	{
		return 1;
	}
	(void)Wifi::Search();
	const uint uStart = GetTickCount();
	do
	{
		Sleep(100);
	} while(Wifi::GetStatus(&Status) && Status.bSearch && GetTickCount() - uStart < SEARCH_TIME && !Keyboard::KillCommand());

	static WIFINETWORK Networks[MAX_NETWORKS];
	const uint uFound = Wifi::List(Networks, MAX_NETWORKS);
	const uint uCount = (uFound < MAX_NETWORKS) ? uFound : MAX_NETWORKS;
	if(!uCount)
	{
		printf("No networks were found.\n");
		return 1;
	}
	printf("\n%-32s  Signal     Channel  Security  Saved\n", "Name");
	for(uint uNetwork = 0; uNetwork < uCount; uNetwork++)
	{
		const WIFINETWORK *pNetwork = &Networks[uNetwork];
		printf("%-32s  %-9s  %-7u  %-8s  %s\n", pNetwork->sName, Wifi::SignalText(pNetwork->iSignal), pNetwork->uChannel, Wifi::SecurityText(pNetwork->uSecurity),
			pNetwork->bSaved ? "Yes" : "");
	}
	return 0;
}

//Each character is displayed as a star. False if CTRL+C was pressed.
static bool AskPassword(char *sOut)
{
	uint uLength = 0;
	printf("Password (nothing if it has none, or is saved): ");
	for(;;)
	{
		const uint cKey = Keyboard::GetKey();
		if(Keyboard::KillCommand() || cKey == '\r' || cKey == '\n')
		{
			break;
		}
		if(cKey == '\b' && uLength)
		{
			uLength = Utf8Before(sOut, uLength);
			printf("\b \b");
		}
		else if(cKey >= ' ' && uLength + UTF8_MAX_BYTES <= WIFI_MAX_PASSWORD)
		{
			uLength += Utf8Encode(cKey, sOut + uLength);
			printf("*");
		}
	}
	sOut[uLength] = '\0';
	printf("\n");
	return !Keyboard::KillCommand();
}

static int Connect(const char *sName)
{
	WIFISTATUS Status;
	char sPassword[WIFI_MAX_PASSWORD + 1];
	if(!GetStatus(&Status) || !AskPassword(sPassword))
	{
		return 1;
	}
	const bool bStarted = Wifi::Connect(sName, sPassword);
	memset(sPassword, 0, sizeof(sPassword));
	if(!bStarted)
	{
		printf("A password has 8 to 63 characters, and a name at most %u.\n", WIFI_MAX_NAME);
		return 1;
	}
	printf("Connecting to %s...\n", sName);
	if(!Wifi::WaitForConnection(CONNECT_TIME, &Status))
	{
		(void)Show();
		if(Status.uState != WIFI_FAILED)
		{
			printf("It is still tried. WIFI displays whether it worked, and WIFI DISCONNECT stops it.\n");
		}
		return 1;
	}
	SYSNETINFO Info;
	const uint uStart = GetTickCount();
	while(Network::GetInfo(&Info) && !Info.bConfigured && GetTickCount() - uStart < CONNECT_TIME && !Keyboard::KillCommand())
	{
		Sleep(100);
	}
	(void)Show();
	char sIp[IP_TEXT_SIZE];
	Network::FormatIp(Info.uIp, sIp);
	printf("   Address . . . . . : %s\n", Info.bConfigured ? sIp : "(waiting for DHCP)");
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//If the arguments start with this word, returns the rest, else NULL. Names can have spaces, so quotes are not needed.
static const char *After(const char *sArguments, const char *sWord)
{
	const uint uLength = strlen(sWord);
	if(strnicmp(sArguments, sWord, uLength) || (sArguments[uLength] && sArguments[uLength] != ' '))
	{
		return NULL;
	}
	sArguments += uLength;
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	return sArguments;
}

//The name without the quotes around it, and without the spaces after it.
static void GetName(const char *sText, char *sOut, uint uSize)
{
	uint uLength = strlen(sText);
	while(uLength && sText[uLength - 1] == ' ')
	{
		uLength--;
	}
	if(uLength >= 2 && sText[0] == '"' && sText[uLength - 1] == '"')
	{
		sText++;
		uLength -= 2;
	}
	uLength = (uLength < uSize) ? uLength : uSize - 1;
	memcpy(sOut, sText, uLength);
	sOut[uLength] = '\0';
}

extern "C" int ApplicationMain(void)
{
	const char *sArguments = GetArguments();
	char sName[WIFI_MAX_NAME + 2]; //One more than allowed, so that it is not just cut.
	const char *sRest;
	while(*sArguments == ' ')
	{
		sArguments++;
	}
	if(!*sArguments)
	{
		return Show();
	}
	if(After(sArguments, "LIST"))
	{
		return List();
	}
	if(After(sArguments, "DISCONNECT"))
	{
		WIFISTATUS Status;
		return (GetStatus(&Status) && Wifi::Disconnect()) ? 0 : 1;
	}
	if((sRest = After(sArguments, "CONNECT")) != NULL && *sRest)
	{
		GetName(sRest, sName, sizeof(sName));
		return Connect(sName);
	}
	if((sRest = After(sArguments, "FORGET")) != NULL && *sRest)
	{
		GetName(sRest, sName, sizeof(sName));
		const bool bForgot = Wifi::Forget(sName);
		printf(bForgot ? "%s is not saved anymore.\n" : "%s was not saved.\n", sName);
		return bForgot ? 0 : 1;
	}
	printf("Usage: WIFI [LIST | CONNECT name | DISCONNECT | FORGET name]\n");
	return 1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
