////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_EDITMENU_H_
#define _FORMS_EDITMENU_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    EditMenu: the menu with Cut, Copy, Paste and Select all, that a right click on a TextBox, TextEditor or ConsoleView displays when the form
        did not give it another one. A control with text that can be copied is an EditTarget, and returns the menu from its ClickMenu().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Menu.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class EditTarget {
public:
	virtual ~EditTarget(void) {}

	virtual bool CanCut(void) = 0;
	virtual bool CanCopy(void) = 0;
	virtual bool CanPaste(void) = 0;
	virtual void Cut(void) = 0;
	virtual void Copy(void) = 0;
	virtual void Paste(void) = 0;
	virtual void SelectAll(void) = 0;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedEditTarget1(void);
	virtual void ReservedEditTarget2(void);
	virtual void ReservedEditTarget3(void);
	virtual void ReservedEditTarget4(void);
};

class EditMenu : public ContextMenu {
public:
	EditMenu(EditTarget *pTarget);

private:
	void OnOpening(Component *pSender);
	void OnCut(Component *pSender) { this->pTarget->Cut(); }
	void OnCopy(Component *pSender) { this->pTarget->Copy(); }
	void OnPaste(Component *pSender) { this->pTarget->Paste(); }
	void OnSelectAll(Component *pSender) { this->pTarget->SelectAll(); }

	EditTarget *pTarget;
	MenuItem *pCut;
	MenuItem *pCopy;
	MenuItem *pPaste;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedEditMenu1(void);
	virtual void ReservedEditMenu2(void);

private:
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
