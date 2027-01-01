////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_COMBOBOX_H_
#define _FORMS_COMBOBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ComboBox: displays the item that is chosen, and opens a list of them all to choose another. The items work like those
        of a ListBox.

            this->Color.Add("Red");
            this->Color.Add("Blue");
            this->Color.SetSelectedIndex(0);
            this->Color.SelectedIndexChanged.Add(this, &MainForm::OnColor);

    A click, Alt+Down or F4 opens the list. The arrow keys choose without opening it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ComboPopup;
class ComboEdit;
class ListBox;

#define COMBOBOX_MAX_ROWS	8		//That the open list displays at once.

class ComboBox : public Control {
public:
	virtual const char *TypeName(void) { return "ComboBox"; }
	ComboBox(void);
	virtual ~ComboBox(void);

	int Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE);
	void Remove(int iIndex);
	void Clear(void);
	int Count(void);
	const char *ItemText(int iIndex);
	void *ItemTag(int iIndex);
	int IndexOf(const char *sText);

	void SetSelectedIndex(int iIndex);		//-1 for none.
	int SelectedIndex(void) { return this->iSelected; }
	const char *SelectedText(void) { return this->ItemText(this->iSelected); }

	//The user can also type a text that is not in the list: Text() is what is there, SetText() changes it. Up and Down walk the items.
	//SelectedIndex() is -1 while the text is a typed one. Off at first.
	void SetEditable(bool bEditable);
	bool Editable(void) const { return this->bEditable; }
	void SelectAll(void);					//All of the text of an editable one.
	bool Focus(void);						//Of an editable one, its text gets the keys.

	void Open(void);
	void CloseList(void);
	bool IsOpen(void);

	EventHandler SelectedIndexChanged;

protected:
	virtual void OnDescribe(FormDescription *pOut);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual void OnTextChanged(void);
	virtual void OnResize(void);

private:
	friend class ComboPopup;
	friend class ComboEdit;

	ListBox *Items(void);
	void Chosen(int iIndex);			//By the user: from the open list, or with a key.
	void Step(int iStep);				//Chooses the next (1) or previous (-1) item.
	void Typed(void);					//The text of the box changed.

	ComboPopup *pPopup;					//Holds the items, also while it is closed.
	int iSelected;
	uint uClosedAt;						//A click that closed the list does not open it again.

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedComboBox1(void);
	virtual void ReservedComboBox2(void);

private:
	ComboEdit *pEdit;	//The box of an editable one, NULL before it was one.
	bool bEditable;
	void *pReserved[3];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
