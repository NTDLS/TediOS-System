////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_NETWORK_CPP_
#define _DESKTOP_NETWORK_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The network on the taskbar: the icon, its popup with the state, and the properties of the address, see Desktop.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/NetworkSettings.h"
#include "Desktop.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIRELESS_APPLICATION	"C:\\Apps\\Wireless\\Wireless.bxe"
#define SETTINGS_DNS_SHOWN		2	//Of the NET_DNS_SERVERS that the file can have.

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

static void FormatAddress(uint uIp, char *sOut)
{
	if(uIp)
	{
		Network::FormatIp(uIp, sOut);
	}
	else{
		strcpy(sOut, "-");
	}
}

//1,000 and less as they are, then in thousands and millions with one decimal.
static void FormatCount(uint uCount, char *sOut, uint uSize)
{
	if(uCount <= 1000)
	{
		snprintf(sOut, uSize, "%u", uCount);
	}
	else if(uCount < 1000000)
	{
		snprintf(sOut, uSize, "%u.%uK", uCount / 1000, uCount / 100 % 10);
	}
	else{
		snprintf(sOut, uSize, "%u.%uM", uCount / 1000000, uCount / 100000 % 10);
	}
}

//A speed in Mbit/s, "-" for 0.
static void FormatSpeed(uint uMbit, char *sOut, uint uSize)
{
	if(!uMbit)
	{
		strcpy(sOut, "-");
	}
	else if(uMbit >= 1000)
	{
		if(uMbit % 1000)
		{
			snprintf(sOut, uSize, "%u.%u Gbps", uMbit / 1000, uMbit % 1000 / 100);
		}
		else{
			snprintf(sOut, uSize, "%u Gbps", uMbit / 1000);
		}
	}
	else{
		snprintf(sOut, uSize, "%u Mbps", uMbit);
	}
}

//The address to the clipboard, nothing without one.
static void CopyAddress(const NetworkState *pState)
{
	if(pState->Info.uIp)
	{
		char sIp[IP_TEXT_SIZE];
		Network::FormatIp(pState->Info.uIp, sIp);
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
static void Apply(const SYSNETINFO *pSettings)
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

NetworkButton::NetworkButton(void)
{
	this->State.Read();
	this->SetText("Network");
}

//Looks every second, and draws the icon again when it is another one.
void NetworkButton::Check(void)
{
	NetworkState Now;
	Now.Read();
	const bool bChanged = Now.bCard != this->State.bCard || Now.bWireless != this->State.bWireless
		|| Now.bConnected != this->State.bConnected || this->Bars(&Now) != this->Bars(&this->State);
	this->State = Now;
	if(bChanged)
	{
		this->Invalidate();
	}
}

//1 to 4 for the signal of Wi-Fi, from -90 dBm, hardly there, to -30, very strong.
int NetworkButton::Bars(const NetworkState *pState)
{
	const int iSignal = pState->Status.iSignal;
	return (iSignal >= -55) ? 4 : (iSignal >= -67) ? 3 : (iSignal >= -78) ? 2 : 1;
}

//A screen for a cable, bars for Wi-Fi, and a cross on it without a connection. Dim without a card.
void NetworkButton::OnPaint(Painter *pPainter)
{
	this->PaintBack(pPainter);
	const int iX = (this->iWidth - 20) / 2;
	const int iMiddle = this->iHeight / 2;
	const uint uColor = this->State.bConnected ? COLOR_TASKBAR_TEXT : COLOR_TASKBAR_DIM;
	if(this->State.bWireless)
	{
		const int iBars = this->State.bConnected ? this->Bars(&this->State) : 0;
		for(int iBar = 0; iBar < 4; iBar++)
		{
			const int iHeight = 4 + iBar * 4;
			pPainter->FillRect(iX + 1 + iBar * 5, iMiddle + 8 - iHeight, 3, iHeight, (iBar < iBars) ? COLOR_TASKBAR_TEXT : COLOR_TASKBAR_DIM);
		}
	}
	else{
		pPainter->DrawRect(iX + 1, iMiddle - 8, 18, 12, uColor);
		pPainter->DrawRect(iX + 2, iMiddle - 7, 16, 10, uColor);
		pPainter->FillRect(iX + 9, iMiddle + 4, 2, 3, uColor);
		pPainter->FillRect(iX + 5, iMiddle + 7, 10, 2, uColor);
	}
	if(!this->State.bConnected)
	{
		for(int iThick = 0; iThick < 2; iThick++)
		{
			pPainter->DrawLine(iX + 12 + iThick, iMiddle, iX + 19 + iThick, iMiddle + 7, COLOR_ERROR);
			pPainter->DrawLine(iX + 12 + iThick, iMiddle + 7, iX + 19 + iThick, iMiddle, COLOR_ERROR);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

NetworkForm::NetworkForm(Taskbar *pTaskbar)
{
	this->pTaskbar = pTaskbar;
}

//Above this place of the taskbar.
void NetworkForm::Open(int iRight, int iBottom)
{
	this->Update();
	this->SetLocation(iRight - this->Width(), iBottom - this->Height());
	this->Show();
}

//What it is now. It changes with a cable, a DHCP answer and each frame.
void NetworkForm::Update(void)
{
	this->State.Read();
	const SYSNETINFO &Info = this->State.Info;
	char sText[96];

	if(this->State.bWireless && this->State.Status.sName[0])
	{
		snprintf(sText, sizeof(sText), "Wi-Fi: %s", this->State.Status.sName);
	}
	else{
		snprintf(sText, sizeof(sText), "%s", !this->State.bCard ? "Network" : this->State.bWireless ? "Wi-Fi" : "Wired network");
	}
	this->Heading.SetText(sText);
	this->Status.SetText(!this->State.bCard ? "No network card" : !this->State.bConnected ? "Not connected"
		: !Info.bConfigured ? "Waiting for an address" : "Connected");

	//The rate of Wi-Fi is that of its status, in kbit/s.
	FormatSpeed(this->State.bWireless ? (this->State.bConnected ? this->State.Status.uSpeed / 1000 : 0) : Info.uSpeed, sText, sizeof(sText));
	this->SpeedValue.SetText(sText);
	FormatAddress(Info.uIp, sText);
	this->IpValue.SetText(sText);
	this->Copy.SetEnabled(Info.uIp != 0);
	this->FromValue.SetText(!this->State.bCard ? "-" : Info.bDhcp ? "DHCP" : "Set by hand");
	FormatAddress(Info.uMask, sText);
	this->MaskValue.SetText(sText);
	FormatAddress(Info.uGateway, sText);
	this->GatewayValue.SetText(sText);

	char sFirst[IP_TEXT_SIZE];
	char sSecond[IP_TEXT_SIZE];
	FormatAddress(Info.uDns[0], sFirst);
	if(Info.uDns[1])
	{
		FormatAddress(Info.uDns[1], sSecond);
		snprintf(sText, sizeof(sText), "%s, %s", sFirst, sSecond);
		this->DnsValue.SetText(sText);
	}
	else{
		this->DnsValue.SetText(sFirst);
	}

	char sSent[16];
	char sReceived[16];
	FormatCount(Info.uFramesOut, sSent, sizeof(sSent));
	FormatCount(Info.uFramesIn, sReceived, sizeof(sReceived));
	snprintf(sText, sizeof(sText), "%s / %s", sSent, sReceived);
	this->FramesValue.SetText(this->State.bCard ? sText : "-");
	this->CardValue.SetText(this->State.bCard ? Info.sCard : "-");
	this->Wireless.SetVisible(this->State.bAdapter);
}

void NetworkForm::OnPaint(Painter *pPainter)
{
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_FACE);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_FRAME);
}

bool NetworkForm::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_ESCAPE)
	{
		this->Close();
		return true;
	}
	return Form::OnKeyDown(pKey);
}

void NetworkForm::OnCopy(Component *pSender)
{
	CopyAddress(&this->State);
}

void NetworkForm::OnWireless(Component *pSender)
{
	this->Close();
	this->pTaskbar->OpenWireless();
}

void NetworkForm::OnProperties(Component *pSender)
{
	this->Close();
	this->pTaskbar->OpenNetworkProperties();
}

void NetworkForm::OnDeactivated(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

NetworkPropertiesForm::NetworkPropertiesForm(void)
{
	this->uThirdDns = 0;
}

//System\Network.yaml as the form shows it. Without the file, or with a mistake in it, it is DHCP, which is what the system uses then.
static void ReadNetworkFile(NETWORKSETTINGS *pOut)
{
	static char sText[NETWORK_SETTINGS_SIZE + 4];
	memset(pOut, 0, sizeof(NETWORKSETTINGS));
	memset(sText, 0, sizeof(sText));
	File Input(NETWORK_SETTINGS_FILE, FILE_READ);
	if(!Input.IsOpen())
	{
		return;
	}
	const uint uSize = Input.Read(sText, NETWORK_SETTINGS_SIZE);
	if(uSize != FILE_ERROR)
	{
		(void)ParseNetworkSettings(sText, pOut);
	}
}

static void SetAddressText(TextBox *pBox, uint uIp)
{
	char sText[IP_TEXT_SIZE] = "";
	if(uIp)
	{
		Network::FormatIp(uIp, sText);
	}
	pBox->SetText(sText);
}

//With what the file says. The boxes that DHCP fills show what it gave, so that it is a start for an own address.
void NetworkPropertiesForm::Open(void)
{
	if(this->IsOpen())
	{
		this->Activate();
		return;
	}
	NETWORKSETTINGS Settings;
	ReadNetworkFile(&Settings);
	SYSNETINFO Now;
	if(!Network::GetInfo(&Now))
	{
		memset(&Now, 0, sizeof(Now));
	}
	const bool bManual = Settings.Info.uIp != 0;
	const bool bOwnDns = Settings.Info.uDns[0] != 0;
	const SYSNETINFO &Shown = bManual ? Settings.Info : Now;
	SetAddressText(&this->Address, Shown.uIp);
	SetAddressText(&this->Mask, Shown.uMask);
	SetAddressText(&this->Gateway, Shown.uGateway);
	SetAddressText(&this->Dns1, bOwnDns ? Settings.Info.uDns[0] : Now.uDns[0]);
	SetAddressText(&this->Dns2, bOwnDns ? Settings.Info.uDns[1] : Now.uDns[1]);
	this->uThirdDns = Settings.Info.uDns[SETTINGS_DNS_SHOWN];
	this->Automatic.SetChecked(!bManual);
	this->Manual.SetChecked(bManual);
	this->OwnDns.SetChecked(bOwnDns);
	this->Error.SetText("");
	this->OnChoice(NULL);
	this->SetLocation((Application::DesktopWidth() - this->Width()) / 2, (Application::DesktopHeight() - this->Height()) / 2);
	this->Show();
	this->Activate();
}

void NetworkPropertiesForm::OnChoice(Component *pSender)
{
	const bool bManual = this->Manual.Checked();
	this->Address.SetEnabled(bManual);
	this->Mask.SetEnabled(bManual);
	this->Gateway.SetEnabled(bManual);
	this->Dns1.SetEnabled(this->OwnDns.Checked());
	this->Dns2.SetEnabled(this->OwnDns.Checked());
	this->Renew.SetEnabled(!bManual);
}

void NetworkPropertiesForm::OnRenew(Component *pSender)
{
	Apply(NULL);
}

void NetworkPropertiesForm::OnCancel(Component *pSender)
{
	this->Close();
}

//Writes the file, so that it stays after a restart, and uses it at once. It is read first like at the start, so that a
//	mistake is told here and not then.
void NetworkPropertiesForm::OnOk(Component *pSender)
{
	static char sFile[1024];
	uint uLength = snprintf(sFile, sizeof(sFile),
		"# Where this system gets its address. It is read when TediOS starts, and by \"ipconfig /reload\".\r\n"
		"# See C:\\Documentation\\Guide\\Network.md.\r\n\r\ndhcp: %s\r\n", this->Manual.Checked() ? "false" : "true");
	if(this->Manual.Checked())
	{
		if(!this->Address.Text()[0])
		{
			this->Error.SetText("Enter an IP address.");
			return;
		}
		uLength += snprintf(sFile + uLength, sizeof(sFile) - uLength, "address: %s\r\n", this->Address.Text());
		if(this->Mask.Text()[0])
		{
			uLength += snprintf(sFile + uLength, sizeof(sFile) - uLength, "mask: %s\r\n", this->Mask.Text());
		}
		if(this->Gateway.Text()[0])
		{
			uLength += snprintf(sFile + uLength, sizeof(sFile) - uLength, "gateway: %s\r\n", this->Gateway.Text());
		}
	}
	if(this->OwnDns.Checked())
	{
		const char *sFirst = this->Dns1.Text()[0] ? this->Dns1.Text() : this->Dns2.Text();
		const char *sSecond = this->Dns1.Text()[0] ? this->Dns2.Text() : "";
		if(!sFirst[0])
		{
			this->Error.SetText("Enter a DNS server.");
			return;
		}
		uLength += snprintf(sFile + uLength, sizeof(sFile) - uLength, "dns: [%s", sFirst);
		if(sSecond[0])
		{
			uLength += snprintf(sFile + uLength, sizeof(sFile) - uLength, ", %s", sSecond);
		}
		if(this->uThirdDns)
		{
			char sThird[IP_TEXT_SIZE];
			Network::FormatIp(this->uThirdDns, sThird);
			uLength += snprintf(sFile + uLength, sizeof(sFile) - uLength, ", %s", sThird);
		}
		uLength += snprintf(sFile + uLength, sizeof(sFile) - uLength, "]\r\n");
	}
	if(uLength >= sizeof(sFile))
	{
		this->Error.SetText("That is too long for an address.");
		return;
	}

	static char sCheck[1024];
	memcpy(sCheck, sFile, uLength + 1);
	NETWORKSETTINGS Settings;
	if(!ParseNetworkSettings(sCheck, &Settings))
	{
		char sText[128];
		snprintf(sText, sizeof(sText), "%s.", Settings.sError);
		sText[0] = (char)ToUpper(sText[0]); //They start small, for the line of ipconfig.
		this->Error.SetText(sText);
		return;
	}
	File Output(NETWORK_SETTINGS_FILE, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE);
	const bool bSaved = Output.IsOpen() && Output.Write(sFile, uLength) == uLength;
	Output.Close();
	Apply(&Settings.Info);
	if(!bSaved)
	{
		MessageBox::Show(this, "The address is used now, but it could not be saved for the next start.", "Network Properties", MB_OK,
			ICON_WARNING);
	}
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Of the taskbar.

void Taskbar::OnNetwork(Component *pSender)
{
	if(this->NetworkPopup.IsOpen())
	{
		this->NetworkPopup.Close();
	}
	else{
		this->NetworkPopup.Open(this->Left() + this->Net.Left() + this->Net.Width(), this->Top());
	}
}

void Taskbar::OnNetworkMenu(Component *pSender)
{
	this->Net.Check();
	this->pNetworkWireless->SetEnabled(this->Net.State.bAdapter);
	this->pNetworkCopy->SetEnabled(this->Net.State.Info.uIp != 0);
	this->pNetworkRenew->SetEnabled(this->Net.State.bCard && this->Net.State.Info.bDhcp);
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
	CopyAddress(&this->Net.State);
}

void Taskbar::OnNetworkRenew(Component *pSender)
{
	Apply(NULL);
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
