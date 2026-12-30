////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PREFERENCES_PREFERENCESFORM_H_
#define _PREFERENCES_PREFERENCESFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PreferencesForm: the form of Preferences. It writes System\Preferences.yaml and Settings.yaml of the desktop. The applications on the desktop
        have the new ones at once: Desktop::PreferencesChanged() for the preferences, and Desktop and Explore see that the file changed.

    What its tabs display is in PreferencesPages.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreferencesFormDesign.h"
#include "PreferencesPages.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PreferencesForm : public PreferencesFormDesign {
public:
	PreferencesForm(void);
	//With what the files have now. iPage is the tab, -1 the first one.
	void Open(int iPage = -1);

private:
	void LoadPages(void);
	void ShowPage(int iPage);
	bool Save(void);			//False if the form has to stay, it says why.
	void OnTab(Component *pSender);
	void OnOk(Component *pSender);
	void OnApply(Component *pSender);
	void OnCancel(Component *pSender);
	void OnRequest(Component *pSender);	//Another start of Preferences asked for a tab.

	PreferencesPage *pPages[PREFERENCES_PAGES];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
