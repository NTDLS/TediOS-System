////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_NETWORKPROPERTIESFORM_CPP_
#define _EXPLORE_NETWORKPROPERTIESFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    NetworkPropertiesForm, see NetworkPropertiesForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Resources.h"
#include "Desktop.h"
#include "Common/String.H"
#include "Common/NetworkSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SETTINGS_DNS_SHOWN		2	//Of the NET_DNS_SERVERS that the file can have.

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

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

NetworkPropertiesForm::NetworkPropertiesForm(void)
{
	this->uThirdDns = 0;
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
	NetworkState::Apply(NULL);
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
		"# Where this system gets its address. It is read when TightOS starts, and by \"ipconfig /reload\".\r\n"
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
	NetworkState::Apply(&Settings.Info);
	if(!bSaved)
	{
		MessageBox::Show(this, "The address is used now, but it could not be saved for the next start.", "Network Properties", MB_OK,
			ICON_WARNING);
	}
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
