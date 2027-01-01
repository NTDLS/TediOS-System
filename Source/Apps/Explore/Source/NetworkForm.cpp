////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_NETWORKFORM_CPP_
#define _EXPLORE_NETWORKFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    NetworkForm, see NetworkForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Resources.h"
#include "Desktop.h"
#include "Common/String.H"
#include "Common/NetworkSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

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
	this->State.CopyAddress();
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
#endif
