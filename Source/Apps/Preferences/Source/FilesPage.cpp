////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PREFERENCES_FILESPAGE_CPP_
#define _PREFERENCES_FILESPAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The tab "Files" of Preferences, see PreferencesPages.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreferencesForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BOX_HEIGHT		24
#define BOX_LEFT		12		//Below a heading.
#define CLEAR_LEFT		220

//The order on the page, and what each is called.
static const struct { uint uSetting; const char *sText; } gBoxes[VIEW_SETTINGS] = {
	{ VIEW_HIDE_EXTENSIONS, "Hide extensions of known file types" },
	{ VIEW_SHOW_HIDDEN, "Show hidden files and directories" },
	{ VIEW_SINGLE_CLICK, "Open items with a single click" },
	{ VIEW_CONFIRM_TRASH, "Ask before moving to the Trash Bin" },
	{ VIEW_NEW_FORM, "Open each directory in a new form" },	//The first of those of Explore.
	{ VIEW_START_IN_LAST, "Open in the directory that was displayed last" },
	{ VIEW_SHOW_TREE, "Show the directory tree" },
	{ VIEW_SHOW_STATUS, "Show the status bar" },
	{ VIEW_REMEMBER_PATHS, "Remember typed paths" }
};
#define FIRST_EXPLORE	4

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FilesPage::FilesPage(void)
{
	this->AddLabel(&this->FilesLabel, "In Explore and on the desktop:", 0, 0);
	int iY = 22;
	for(int iRow = 0; iRow < VIEW_SETTINGS; iRow++)
	{
		if(iRow == FIRST_EXPLORE)
		{
			this->AddLabel(&this->ExploreLabel, "In Explore:", 0, iY + 8);
			iY += 30;
		}
		CheckBox *pBox = &this->Boxes[gBoxes[iRow].uSetting];
		pBox->SetText(gBoxes[iRow].sText);
		pBox->SetBounds(BOX_LEFT, iY, (gBoxes[iRow].uSetting == VIEW_REMEMBER_PATHS) ? CLEAR_LEFT - BOX_LEFT - 8 : 400 - BOX_LEFT, BOX_HEIGHT);
		this->Add(pBox);
		iY += BOX_HEIGHT;
	}
	this->ClearButton.SetText("Clear");
	this->ClearButton.SetBounds(CLEAR_LEFT, iY - BOX_HEIGHT - 1, 76, 26);
	this->ClearButton.Click.Add(this, &FilesPage::OnClear);
	this->Add(&this->ClearButton);
}

void FilesPage::Load(Preferences *pPrefs)
{
	(void)ViewSettings::Check();
	for(uint uSetting = 0; uSetting < VIEW_SETTINGS; uSetting++)
	{
		this->bLoaded[uSetting] = ViewSettings::Get(uSetting);
		this->Boxes[uSetting].SetChecked(this->bLoaded[uSetting]);
	}
}

//Only what differs, so that a change in the file or in the menu of Explore stays.
bool FilesPage::StoreDesktop(void)
{
	for(uint uSetting = 0; uSetting < VIEW_SETTINGS; uSetting++)
	{
		const bool bNow = this->Boxes[uSetting].Checked();
		if(bNow != this->bLoaded[uSetting])
		{
			if(!ViewSettings::Set(uSetting, bNow))
			{
				return false;
			}
			this->bLoaded[uSetting] = bNow;
		}
	}
	return true;
}

//At once, not with OK.
void FilesPage::OnClear(Component *pSender)
{
	if(MessageBox::Show(this->FindForm(), "Forget the paths that were typed in Explore?", "Clear typed paths", MB_YESNO, ICON_QUESTION) == DIALOG_YES
		&& !ViewSettings::ClearTypedPaths())
	{
		MessageBox::Show(this->FindForm(), FileSystem::LastErrorText(), "Clear typed paths", MB_OK, ICON_ERROR);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
