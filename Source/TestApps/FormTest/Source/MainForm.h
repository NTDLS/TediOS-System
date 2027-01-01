////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMTEST_MAINFORM_H_
#define _FORMTEST_MAINFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm: the form of MainForm.form.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "SecondForm.h"
#include "MainFormDesign.h"
#include "ControlsForm.h"
#include "PicturesForm.h"
#include "Resources.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MainForm : public MainFormDesign {
public:
	MainForm(void);

protected:
	virtual bool OnClosing(void);

private:
	void ShowSize(void);
	void OnGreet(Component *pSender);
	void OnCount(Component *pSender);
	void OnSecond(Component *pSender);
	void OnShowControls(Component *pSender);
	void OnShowPictures(Component *pSender);
	void OnActivated(Component *pSender);
	void OnAnother(Component *pSender);
	void OnAbout(Component *pSender);
	void OnQuit(Component *pSender);
	void OnBlue(Component *pSender);
	void OnGray(Component *pSender);
	void OnDisable(Component *pSender);
	void OnResized(Component *pSender);
	void OnTick(Component *pSender);
	SecondForm Other;
	ControlsForm Controls;
	PicturesForm Pictures;
	bool bStarted;
	uint uClicks;
	uint uSeconds;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
