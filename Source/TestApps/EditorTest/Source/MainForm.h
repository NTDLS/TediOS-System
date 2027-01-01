////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EDITORTEST_MAINFORM_H_
#define _EDITORTEST_MAINFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm: the form of MainForm.form.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Resources.h"
#include "SelfTest.h"
#include "MainFormDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class MainForm : public MainFormDesign {
public:
	MainForm(void);
	void Load(const char *sPath);
	int SelfTest(void);

private:
	void UpdateItems(void);
	void OnNumbers(Component *pSender);
	void OnFolding(Component *pSender);
	void OnWrap(Component *pSender);
	void OnSpaces(Component *pSender);
	void OnReadOnly(Component *pSender);
	void OnEnabled(Component *pSender);
	void OnFont(Component *pSender);
	void OnComplete(Component *pSender);
	void OnTip(Component *pSender);
	void OnFind(Component *pSender);
	void OnSquiggle(Component *pSender);
	void OnSelfTest(Component *pSender);
	void OnCursorMoved(Component *pSender);
	void OnChanged(Component *pSender);
	void OnNotified(Component *pSender);
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
