////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIRELESS_MAINFORM_H_
#define _WIRELESS_MAINFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm: the Wi-Fi networks that are there, the connection, and the address that it got. It asks the system twice a second: other applications can change it too.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "MainFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_NETWORKS	64

class MainForm : public MainFormDesign {
public:
	MainForm(void);

private:
	void Refresh(void);					//What the system says now.
	void DisplayStatus(void);
	void DisplayList(void);
	void UpdateButtons(void);
	void Connect(const char *sName, const char *sPassword, bool bSave);
	void AskAndConnect(const char *sName);
	const WIFINETWORK *Selected(void);	//NULL if there is none.
	bool IsWanted(const char *sName);	//The system is connected to this network, or tries it.

	void OnActivated(Component *pSender);
	void OnTick(Component *pSender);
	void OnSelected(Component *pSender);
	void OnConnect(Component *pSender);
	void OnDisconnect(Component *pSender);
	void OnForget(Component *pSender);
	void OnSearch(Component *pSender);
	void OnOther(Component *pSender);

	bool bAdapter;
	WIFISTATUS Now;
	WIFINETWORK Networks[MAX_NETWORKS];	//Those in the list, in the same order.
	uint uNetworks;
	bool bWaiting;						//The user has just wanted a connection: if the password is wrong, they are asked again.
	bool bBusy;							//A dialog is open.
	uint uSearched;						//When the last search has started.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
