////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIRELESS_MAINFORM_CPP_
#define _WIRELESS_MAINFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of MainForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#include "MainForm.h"
#include "PasswordForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SEARCH_AGAIN	20000	//Milliseconds. Only without a connection: a search would slow it down.

enum COLUMN { COLUMN_NAME, COLUMN_SIGNAL, COLUMN_BAND, COLUMN_SECURITY, COLUMN_SAVED };

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MainForm::MainForm(void)
{
	this->bAdapter = this->bWaiting = this->bBusy = false;
	this->uNetworks = 0;
	this->uSearched = GetTickCount();
	memset(&this->Now, 0, sizeof(this->Now));
	(void)Wifi::Search();
	this->Refresh();
	this->List.Focus();
}

const WIFINETWORK *MainForm::Selected(void)
{
	const int iRow = this->List.SelectedRow();
	return (iRow >= 0 && iRow < (int)this->uNetworks) ? &this->Networks[iRow] : NULL;
}

bool MainForm::IsWanted(const char *sName)
{
	return this->Now.uState > WIFI_FAILED && strcmp(this->Now.sName, sName) == 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MainForm::Refresh(void)
{
	const bool bHad = this->bAdapter;
	this->bAdapter = Wifi::GetStatus(&this->Now);
	if(this->bAdapter && (!bHad || (this->Now.uState <= WIFI_SEARCHING && GetTickCount() - this->uSearched >= SEARCH_AGAIN)))
	{
		this->uSearched = GetTickCount();
		(void)Wifi::Search();
	}
	this->DisplayStatus();
	this->DisplayList();
	this->UpdateButtons();
}

void MainForm::DisplayStatus(void)
{
	char sText[WIFI_TEXT_SIZE + 64] = "There is no adapter for Wi-Fi. Plug one in.";
	char sAddress[96] = "";
	if(this->bAdapter)
	{
		Wifi::DescribeStatus(&this->Now, sText, sizeof(sText));
	}
	SYSNETINFO Info;
	if(this->bAdapter && this->Now.uState == WIFI_CONNECTED && Network::GetInfo(&Info))
	{
		char sIp[IP_TEXT_SIZE];
		Network::FormatIp(Info.uIp, sIp);
		if(strcmp(Info.sCard, this->Now.sCard))
		{
			snprintf(sAddress, sizeof(sAddress), "The system uses the cable of %s.", Info.sCard);
		}
		else{
			snprintf(sAddress, sizeof(sAddress), Info.bConfigured ? "Address: %s" : "Waiting for an address...", sIp);
		}
	}
	this->StateLabel.SetText(sText);
	this->AddressLabel.SetText(sAddress);

	sText[0] = '\0';
	if(this->bAdapter && this->Now.uState == WIFI_CONNECTED)
	{
		snprintf(sText, sizeof(sText), "%s   Channel %u   %s (%d dBm)   %u MBit/s%s", this->Now.sCard, this->Now.uChannel, Wifi::SignalText(this->Now.iSignal), this->Now.iSignal,
			this->Now.uSpeed / 1000, this->Now.bSearch ? "   Searching..." : "");
	}
	else if(this->bAdapter)
	{
		snprintf(sText, sizeof(sText), "%s%s", this->Now.sCard, this->Now.bSearch ? "   Searching..." : "");
	}
	this->Status.SetText(sText);
}

//The selection stays at the same network, wherever that is now.
void MainForm::DisplayList(void)
{
	char sSelected[WIFI_MAX_NAME + 1] = "";
	if(this->Selected())
	{
		strcpy(sSelected, this->Selected()->sName);
	}
	const uint uFound = this->bAdapter ? Wifi::List(this->Networks, MAX_NETWORKS) : 0;
	this->uNetworks = (uFound < MAX_NETWORKS) ? uFound : MAX_NETWORKS;
	if(this->List.RowCount() != (int)this->uNetworks)
	{
		this->List.SetRowCount(this->uNetworks);
	}
	int iSelect = -1;
	for(uint uRow = 0; uRow < this->uNetworks; uRow++)
	{
		const WIFINETWORK *pNetwork = &this->Networks[uRow];
		this->List.SetCell(uRow, COLUMN_NAME, pNetwork->sName);
		this->List.SetCell(uRow, COLUMN_SIGNAL, Wifi::SignalText(pNetwork->iSignal));
		this->List.SetCell(uRow, COLUMN_BAND, (pNetwork->uChannel <= 14) ? "2.4 GHz" : "5 GHz");
		this->List.SetCell(uRow, COLUMN_SECURITY, Wifi::SecurityText(pNetwork->uSecurity));
		this->List.SetCell(uRow, COLUMN_SAVED, pNetwork->bSaved ? "Yes" : "");
		iSelect = strcmp(pNetwork->sName, sSelected) ? iSelect : (int)uRow;
	}
	if(this->List.SelectedRow() != iSelect)
	{
		this->List.SetSelectedRow(iSelect);
	}
}

void MainForm::UpdateButtons(void)
{
	const WIFINETWORK *pNetwork = this->Selected();
	this->ConnectButton.SetEnabled(pNetwork && !this->IsWanted(pNetwork->sName));
	this->DisconnectButton.SetEnabled(this->bAdapter && this->Now.uState > WIFI_FAILED);
	this->ForgetButton.SetEnabled(pNetwork && pNetwork->bSaved);
	this->SearchButton.SetEnabled(this->bAdapter && !this->Now.bSearch);
	this->OtherButton.SetEnabled(this->bAdapter);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MainForm::Connect(const char *sName, const char *sPassword, bool bSave)
{
	this->bWaiting = Wifi::Connect(sName, sPassword, bSave);
	this->Refresh();
}

//sName is "" for a network that hides.
void MainForm::AskAndConnect(const char *sName)
{
	this->bBusy = true;
	PasswordForm *pDialog = new PasswordForm(sName);
	if(pDialog->ShowDialog(this) == DIALOG_OK)
	{
		this->Connect(pDialog->Name(), pDialog->Password(), pDialog->Save());
	}
	delete pDialog;
	this->bBusy = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void MainForm::OnActivated(Component *pSender)
{
	this->Refresh();
}

void MainForm::OnTick(Component *pSender)
{
	this->Refresh();
	if(!this->bWaiting || this->bBusy)
	{
		return;
	}
	if(this->Now.uState == WIFI_CONNECTED || this->Now.uState == WIFI_IDLE)
	{
		this->bWaiting = false;
	}
	else if(this->Now.uState == WIFI_FAILED)
	{
		this->bWaiting = false;
		char sText[WIFI_TEXT_SIZE];
		char sName[WIFI_MAX_NAME + 1];
		const bool bPassword = (this->Now.uError == WIFIERROR_KEY);
		Wifi::DescribeStatus(&this->Now, sText, sizeof(sText));
		strcpy(sName, this->Now.sName);
		this->bBusy = true;
		MessageBox::Show(this, sText, this->Text(), MB_OK, ICON_WARNING);
		this->bBusy = false;
		if(bPassword)
		{
			this->AskAndConnect(sName);
		}
	}
}

void MainForm::OnSelected(Component *pSender)
{
	this->UpdateButtons();
}

void MainForm::OnConnect(Component *pSender)
{
	const WIFINETWORK *pNetwork = this->Selected();
	if(!pNetwork || this->IsWanted(pNetwork->sName))
	{
		return;
	}
	char sName[WIFI_MAX_NAME + 1];
	strcpy(sName, pNetwork->sName); //The list changes while a dialog is open.
	if(pNetwork->uSecurity == WIFISECURITY_OTHER)
	{
		this->bBusy = true;
		MessageBox::Show(this, "TightOS can only connect to networks with WPA2, or without a password.", this->Text(), MB_OK, ICON_WARNING);
		this->bBusy = false;
	}
	else if(pNetwork->uSecurity == WIFISECURITY_OPEN || pNetwork->bSaved)
	{
		this->Connect(sName, "", true);
	}
	else{
		this->AskAndConnect(sName);
	}
}

void MainForm::OnDisconnect(Component *pSender)
{
	this->bWaiting = false;
	(void)Wifi::Disconnect();
	this->Refresh();
}

void MainForm::OnForget(Component *pSender)
{
	const WIFINETWORK *pNetwork = this->Selected();
	if(pNetwork)
	{
		(void)Wifi::Forget(pNetwork->sName);
		this->Refresh();
	}
}

void MainForm::OnSearch(Component *pSender)
{
	this->uSearched = GetTickCount();
	(void)Wifi::Search();
	this->Refresh();
}

void MainForm::OnOther(Component *pSender)
{
	this->AskAndConnect("");
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
