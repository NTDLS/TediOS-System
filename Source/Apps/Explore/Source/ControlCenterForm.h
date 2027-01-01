////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EXPLORE_CONTROLCENTERFORM_H_
#define _EXPLORE_CONTROLCENTERFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ControlCenterForm: Opens above the taskbar, and closes when another form is activated. It only shows the rows for what the PC has.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ControlCenterFormDesign.h"
#include "QuickTile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Taskbar;
class StatusButton;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Opens above the taskbar, and closes when another form is activated. It only shows the rows for what the PC has.
class ControlCenterForm : public ControlCenterFormDesign {
public:
	ControlCenterForm(Taskbar *pTaskbar, StatusButton *pStatus);
	void Open(int iRight, int iBottom);
	void Update(void);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnPowerChanged(void);

private:
	void OnBrightness(Component *pSender);
	void OnLevel(Component *pSender);
	void OnMute(Component *pSender);
	void OnWifi(Component *pSender);
	void OnWifiSettings(Component *pSender);
	void OnEthernet(Component *pSender);
	void OnSettings(Component *pSender);
	void OnDeactivated(Component *pSender);

	Taskbar *pTaskbar;
	StatusButton *pStatus;
	QuickTile Wifi;
	QuickTile WifiMore;			//The ">" beside it, for its card.
	QuickTile Ethernet;
	QuickTile Mute;
	QuickTile Gear;
	int iRight;
	int iBottom;
	int iSoundLine;				//Lines between the parts, -1 for none.
	int iBottomLine;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
