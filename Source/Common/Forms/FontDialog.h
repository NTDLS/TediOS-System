////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FONTDIALOG_H_
#define _FORMS_FONTDIALOG_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FontDialog: chooses a font of System\Fonts, its size and whether it is bold, with an example of how it looks. The first one of the
        list is the font that the user has for all forms, which is NULL:

            FontDialog Dialog;
            Dialog.SetFixedWidthOnly(true);		//A TextEditor needs that.
            Dialog.SetSelectedFont(this->Editor.TextFont());
            if(Dialog.ShowDialog(this) == DIALOG_OK)
            {
                this->Editor.SetFont(Dialog.SelectedFont());
            }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Form.h"
#include "Label.h"
#include "Button.h"
#include "ListBox.h"
#include "CheckBox.h"
#include "FontDialogDesign.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FONTDIALOG_MAX_FONTS	64

class FontDialog : public FontDialogDesign {
public:
	virtual const char *TypeName(void) { return "FontDialog"; }
	FontDialog(void);

	void SetFixedWidthOnly(bool bFixedOnly) { this->bFixedOnly = bFixedOnly; }	//Not the others. False at first.
	void SetSelectedFont(const Font *pFont) { this->pSelected = pFont; }
	const Font *SelectedFont(void) { return this->pSelected; }		//NULL for the font of all forms.

protected:
	virtual void OnClosed(void);

private:
	void LoadFonts(void);
	void ShowSelection(void);
	void OnShown(Component *pSender);
	void OnChanged(Component *pSender);
	void OnOk(Component *pSender);

	bool bFixedOnly;
	bool bLoading;
	bool bLoaded;				//Since it was displayed.
	const Font *pSelected;
	const Font *pCurrent;		//In the lists, only the selected one after OK.
	FONTINFO Infos[FONTDIALOG_MAX_FONTS];

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedFontDialog1(void);
	virtual void ReservedFontDialog2(void);

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
