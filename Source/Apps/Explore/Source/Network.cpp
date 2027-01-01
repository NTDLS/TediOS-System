////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_NETWORK_CPP_
#define _DESKTOP_NETWORK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The network of the taskbar: its icons, the popup with its details, and the properties of the address, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/NetworkSettings.h"
#include "Resources.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIRELESS_APPLICATION	"C:\\Apps\\Wireless\\Wireless.bxe"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//What there is to show. Everything is 0 without a card.
void NetworkState::Read(void)
{
	memset(this, 0, sizeof(NetworkState));
	this->bCard = Network::GetInfo(&this->Info);
	this->bAdapter = Wifi::GetStatus(&this->Status);
	//A card with a cable is used before the Wi-Fi adapter, so the adapter being there does not mean that it is used.
	this->bWireless = this->bCard && this->bAdapter && strcmp(this->Status.sCard, this->Info.sCard) == 0;
	this->bConnected = this->bCard && !this->Info.bNoLink && (!this->bWireless || this->Status.uState == WIFI_CONNECTED);
}

//The address to the clipboard, nothing without one.
void NetworkState::CopyAddress(void) const
{
	if(this->Info.uIp)
	{
		char sIp[IP_TEXT_SIZE];
		Network::FormatIp(this->Info.uIp, sIp);
		(void)Clipboard::SetText(sIp, strlen(sIp));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Asking DHCP waits for the answer, so it is done in a thread: the taskbar goes on.

static SYSNETINFO gApply;
static volatile bool gApplying = false;

static int ApplyThread(void *pArgument)
{
	if(pArgument)
	{
		(void)Network::Configure(&gApply);
	}
	else{
		(void)Network::UseDhcp();
	}
	gApplying = false;
	return 0;
}

//pSettings NULL: asks DHCP again. Nothing while the last one still waits.
void NetworkState::Apply(const SYSNETINFO *pSettings)
{
	if(gApplying)
	{
		return;
	}
	gApplying = true;
	if(pSettings)
	{
		gApply = *pSettings;
	}
	uint uThread;
	if(!CreateThread(ApplyThread, pSettings ? &gApply : NULL, &uThread))
	{
		gApplying = false;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//1 to 4 bars for the signal of Wi-Fi, from -90 dBm, hardly there, to -30, very strong, and a cross without a connection.
const Image *NetworkState::WifiIcon(void) const
{
	if(!this->bWireless || !this->bConnected)
	{
		return Resources::NetworkWifiOff.GetImage();
	}
	const int iSignal = this->Status.iSignal;
	return (iSignal >= -55) ? Resources::NetworkWifi4.GetImage() : (iSignal >= -67) ? Resources::NetworkWifi3.GetImage()
		: (iSignal >= -78) ? Resources::NetworkWifi2.GetImage() : Resources::NetworkWifi1.GetImage();
}

//A screen for a cable, else that of Wi-Fi. Without a card it is that of a cable, with a cross.
const Image *NetworkState::Icon(void) const
{
	if(!this->bWireless)
	{
		return this->bConnected ? Resources::NetworkWired.GetImage() : Resources::NetworkWiredOff.GetImage();
	}
	return this->WifiIcon();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Of the taskbar.

void Taskbar::OnNetworkMenu(Component *pSender)
{
	this->Status.Network.Read();
	this->pNetworkWireless->SetEnabled(this->Status.Network.bAdapter);
	this->pNetworkCopy->SetEnabled(this->Status.Network.Info.uIp != 0);
	this->pNetworkRenew->SetEnabled(this->Status.Network.bCard && this->Status.Network.Info.bDhcp);
}

void Taskbar::OnNetworkProperties(Component *pSender)
{
	this->OpenNetworkProperties();
}

void Taskbar::OnNetworkWireless(Component *pSender)
{
	this->OpenWireless();
}

void Taskbar::OnNetworkCopy(Component *pSender)
{
	this->Status.Network.CopyAddress();
}

void Taskbar::OnNetworkRenew(Component *pSender)
{
	NetworkState::Apply(NULL);
}

void Taskbar::OpenNetworkProperties(void)
{
	this->NetworkProperties.Open();
}

void Taskbar::OpenWireless(void)
{
	this->OpenPath(WIRELESS_APPLICATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
