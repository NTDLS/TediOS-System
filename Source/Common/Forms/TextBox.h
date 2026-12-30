////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TEXTBOX_H_
#define _FORMS_TEXTBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextBox: one line of text that the user can change. The arrows, Home and End move the caret, with Shift they
        select, Ctrl+A selects all and the mouse selects by dragging. TextChanged is raised for every change.
    Ctrl+X, Ctrl+C and Ctrl+V (and Shift+Delete, Ctrl+Insert, Shift+Insert) use the clipboard, and so does the menu of a right click. Of a text
        with several lines, the first one is pasted. A password can not be copied.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "EditMenu.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class TextBox : public Control, public EditTarget {
public:
	virtual const char *TypeName(void) { return "TextBox"; }
	TextBox(void);
	virtual ~TextBox(void);

	void SetMaxLength(uint uMaxLength);			//255 by default.
	uint MaxLength(void) { return this->uMaxLength; }
	void SetReadOnly(bool bReadOnly);
	bool ReadOnly(void) { return this->bReadOnly; }
	void SetPasswordChar(char cPassword);		//Displayed instead of every character, 0 for none.
	void SetPlaceholder(const char *sText);		//Displayed in gray while there is no text, like what to type. "" for none.
	const char *Placeholder(void) { return this->sPlaceholder ? this->sPlaceholder : ""; }

	void Select(int iStart, int iLength);
	virtual void SelectAll(void);
	virtual bool CanCut(void) { return this->CanCopy() && !this->bReadOnly; }
	virtual bool CanCopy(void) { return this->SelectionLength() > 0 && !this->cPassword; }
	virtual bool CanPaste(void);
	virtual void Cut(void);
	virtual void Copy(void);
	virtual void Paste(void);
	int SelectionStart(void);
	int SelectionLength(void);

protected:
	virtual ContextMenu *ClickMenu(void);
	virtual void OnDescribe(FormDescription *pOut);
	virtual void OnPaint(Painter *pPainter);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual bool TakesKey(const KEYPRESS *pKey);
	virtual uint PointerAt(int iX, int iY);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnTextChanged(void);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);

private:
	void Replace(const char *sText, int iLength);	//Instead of the selection.
	void MoveCaret(int iTo, bool bSelect);
	void ScrollToCaret(void);
	int CharAt(int iX);
	int Length(void);
	int WidthOf(int iChar);				//Of one character, as it is displayed.

	int iCaret;			//Before this character.
	int iAnchor;		//The other end of the selection, iCaret if there is none.
	int iScroll;		//The first character that is displayed.
	uint uMaxLength;
	bool bReadOnly;
	bool bEditing;		//The text changes by typing, not by SetText().
	char cPassword;
	char *sPlaceholder;	//NULL for none.
	EditMenu *pEditMenu;	//Made when it is needed.

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedTextBox1(void);
	virtual void ReservedTextBox2(void);
	virtual void ReservedTextBox3(void);
	virtual void ReservedTextBox4(void);

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
