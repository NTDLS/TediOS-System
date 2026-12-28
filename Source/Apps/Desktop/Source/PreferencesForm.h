////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_PREFERENCESFORM_H_
#define _DESKTOP_PREFERENCESFORM_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    PreferencesForm: the form for the settings of the user, "Preferences..." in the menu of Task and of the right button on the desktop.
        It writes System\Preferences.yaml, and the color and the size of the desktop to Settings.yaml of Desktop. The applications on the
        desktop have the new ones at once, see Desktop::PreferencesChanged().

    What its tabs display is in PreferencesPages.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreferencesFormDesign.h"
#include "PreferencesPages.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class PreferencesForm : public PreferencesFormDesign {
public:
	PreferencesForm(void);
	//With what the files have now, in the middle of the screen. iPage is the tab, -1 the one that it had.
	void Open(int iPage = -1);

	EventHandler Saved;			//Settings.yaml may have changed.

private:
	void LoadPages(void);
	void ShowPage(int iPage);
	bool Save(void);			//False if the form has to stay, it says why.
	void OnTab(Component *pSender);
	void OnOk(Component *pSender);
	void OnApply(Component *pSender);
	void OnCancel(Component *pSender);

	PreferencesPage *pPages[PREFERENCES_PAGES];
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
