////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TABSTRIP_H_
#define _FORMS_TABSTRIP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TabStrip: a row of tabs, one of them selected. It has only the tabs: the form displays what belongs to the selected one:

            this->Tabs.Add("Results");
            this->Tabs.Add("Messages");
            this->Tabs.SelectedIndexChanged.Add(this, &MainForm::OnTab);	//this->Grid.SetVisible(this->Tabs.SelectedIndex() == 0); ...

    Tabs that can be closed, like those of an editor, have a "x", and the middle mouse button does the same. It only says so, the form decides:

            this->Tabs.SetCloseButtons(true);
            this->Tabs.CloseClicked.Add(this, &MainForm::OnCloseTab);		//... this->Tabs.Remove(this->Tabs.ClosingIndex());

    A tab can have a color, and can be pinned: it then has a pin instead of the "x". With SetMovable() the user drags the tabs to another order,
        and TabMoved says which one went where, for what the form keeps in the same order.

    The left and right arrow keys select another tab while it has the focus. When there is no room for all tabs there are two arrows at the
        right, and the mouse wheel moves them too.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TABSTRIP_TEXT_SIZE	64		//Characters, with the zero at the end.
#define TABSTRIP_HEIGHT		24

class TabStrip : public Control {
public:
	virtual const char *TypeName(void) { return "TabStrip"; }
	TabStrip(void);
	virtual ~TabStrip(void);

	int Add(const char *sText);			//Returns its index, -1 without memory.
	void Remove(int iIndex);			//If it was selected, the one after it is, or the last one. Raises SelectedIndexChanged then, if there is one.
	void SetTabText(int iIndex, const char *sText);
	const char *TabText(int iIndex);	//"" if there is none.
	void SetCloseButtons(bool bShow);
	void Clear(void);					//Without tabs, the first one that is added is selected.
	int Count(void) { return this->iCount; }
	int TabsWidth(void);				//Of all tabs together.
	void SetSelectedIndex(int iIndex);
	int SelectedIndex(void) { return this->iSelected; }
	int ClosingIndex(void) { return this->iClosing; }	//During CloseClicked.
	void SetTabColor(int iIndex, uint uColor);		//A line at the top of the tab, 0x00RRGGBB. 0 for none.
	uint TabColor(int iIndex);
	void SetTabPinned(int iIndex, bool bPinned);	//A pin instead of the "x", and the middle button does not close it.
	bool TabPinned(int iIndex);
	void Move(int iFrom, int iTo);					//The selected one stays selected. Raises TabMoved.
	void SetMovable(bool bMovable) { this->bMovable = bMovable; }	//The user drags tabs with the left button.
	int MovedFrom(void) { return this->iMovedFrom; }	//During TabMoved.
	int MovedTo(void) { return this->iMovedTo; }

	EventHandler SelectedIndexChanged;	//Also by the application.
	EventHandler CloseClicked;
	EventHandler TabMoved;				//By the user, or Move().

protected:
	virtual void OnDescribe(FormDescription *pOut);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

private:
	TabStrip(const TabStrip &);
	TabStrip &operator=(const TabStrip &);

	int TabWidth(int iIndex);
	int TabAt(int iX, int iY, bool *pOnClose);	//-1 if there is none.
	int Room(void);						//For the tabs, without the arrows.
	void ScrollTo(int iTo);
	void ShowSelected(void);			//Scrolls so that it can be seen.
	void PaintArrow(Painter *pPainter, int iX, bool bLeft);

	struct TAB {
		char sText[TABSTRIP_TEXT_SIZE];
		uint uColor;
		bool bPinned;
	};
	TAB *pTabs;
	int iCount;
	int iCapacity;
	int iSelected;
	int iScroll;						//Pixels of the tabs that are left of what is displayed.
	int iClosing;
	int iHotClose;						//The tab with the "x" under the mouse, -1 for none.
	bool bCloseButtons;
	bool bMovable;
	int iDragged;						//The tab that the mouse moves, -1 for none.
	int iMovedFrom;
	int iMovedTo;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedTabStrip1(void);
	virtual void ReservedTabStrip2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
