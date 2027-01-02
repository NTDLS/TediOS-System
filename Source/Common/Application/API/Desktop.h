///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_DESKTOP_H_
#define _API_DESKTOP_H_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The desktop that the application is on: the screen where its forms are, see "Documentation/Forms/Design.md". A
        application is on the desktop of the application that started it. One with forms that was started elsewhere joins the
        desktop that runs. Applications use the Forms library, not this.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace Desktop {
	bool Create(uint uWidth, uint uHeight, uint uColor); //Turns the console into a desktop. False if it is on one already.
	bool GetInfo(SYSDESKTOPINFO *pOut);					//False if the application is on no desktop.
	bool IsRunning(void);								//There is a desktop, also when this application is not on it.
	bool Join(void);									//Puts this application on the desktop that runs. False if there is none.
	uint List(SYSFORMINFO *pOut, uint uMaxCount);		//All forms, from the top down, also those that did not fit.
	bool SetWorkArea(int iX, int iY, uint uWidth, uint uHeight); //For the owner: what maximized forms get.

	bool SetSize(uint uWidth, uint uHeight);			//Another size of Graphics::GetMode(). The forms stay.

	//Every application on the desktop reads the preferences and the theme again, and draws its forms with them. Call it after a change of the files.
	bool PreferencesChanged(void);

	//The next event for any form of this application. False if the time was up or CTRL+C came.
	bool WaitEvent(FORMEVENT *pOut, uint uTimeout = WAIT_FOREVER);

	bool Activate(uint uForm);							//Any form, also of other applications. Displays it again if it is minimized.
	bool SetState(uint uForm, uint uState);				//FORMSTATE_*. Any form, but only for the owner of the desktop: the taskbar.

	//The icon of any form: FORM_ICON_SIZE * FORM_ICON_SIZE pixels of 0xAARRGGBB. False if it has none. SYSFORMINFO::uIcon says when it is another one.
	bool GetIcon(uint uForm, uint *pOut);

	//The icon that a form has beside the clock, see SYS_FORM_SETTRAY. ClickTray() is for the owner of the desktop: TRAY_* at a place on the screen.
	bool SetTray(uint uForm, const SYSTRAYICON *pIcon);	//NULL removes it. Forms use Form::SetTrayIcon().
	bool GetTray(uint uForm, SYSTRAYICON *pOut);
	bool ClickTray(uint uForm, uint uWhat, int iX, int iY);

	//The pixels of any form as 0x00RRGGBB, also when others cover it, or of the whole screen with 0. The size has to be the one that it has now.
	bool Capture(uint uForm, uint *pOut, uint uWidth, uint uHeight);

	//List(), Activate(), Capture() and these two also work for an application that is on no desktop: with the one in front.
	bool RequestClose(uint uForm);						//As if the user closes it: it can ask a question first. Any form.
	//What is on any form, as text: see FormDescription.h. Returns the length, also if it did not fit. 0 if its application does not answer in time.
	uint Describe(uint uForm, char *pOut, uint uBytes, uint uTimeout);
	bool AnswerDescribe(uint uId, const char *pText, uint uBytes);	//The answer to FORMEVENT_DESCRIBE. The Forms library does that.

	//Drags files from a form of this application to any other, while uButton is down on it: see SYS_DRAG_START. Forms use Form::DoDragFiles().
	bool StartDrag(uint uForm, const char *const *sPaths, uint uCount, uint uButton);
	char **GetDrag(uint uId, uint *pCount);				//Release it with one free(), the paths too. NULL if there are none, or without memory.
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
