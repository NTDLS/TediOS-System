////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUPSTUB_SETUPFORM_H_
#define _SETUPSTUB_SETUPFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SetupForm: a Wizard of three pages: what it is, with the license, then the options, then what to do at the end. The controls
        of each page are on a Panel of its own, see SetupForm.form.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/STDLib.H"
#include "../../../Common/String.H"
#include "../../../Common/sprintf.H"
#include "../../../Common/Forms/Forms.h"
#include "../../../Common/FileTools/FileJob.h"
#include "../../../Common/Setup/Setup.h"
#include "SetupFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SetupForm : public SetupFormDesign {
public:
	SetupForm(SetupPackage *pPackage);

private:
	void AddIntroPage(void);
	void AddOptionsPage(void);
	void AddFinishPage(void);
	void OnNext(Component *pSender);
	void OnCancel(Component *pSender);
	void ShowFinishPage(void);
	static bool OnAsk(void *pUser, const char *sPath, const char *sVersion);
	void Install(void);
	void Finish(void);
	SetupPackage *pPackage;
	Wizard Steps;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
