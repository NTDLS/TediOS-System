////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TOOLBAR_H_
#define _FORMS_TOOLBAR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ToolBar: a row of buttons with small pictures. The form gives it its place, usually at the top of ContentRect():

            this->pSaveButton = this->Tools.Add(Resources::Save.GetImage(), "Save", this, &MainForm::OnSave);	//Its picture, see Imaging/Resource.h, and what it does.
            this->Tools.AddSeparator();
            this->pSaveButton->SetEnabled(false);

    The hint of a button is displayed in a ToolTip when the mouse rests on it. The form can also display it, for example in its status bar:
        HintChanged is raised when the mouse goes to another one, and Hint() is the text, or "". The bar never gets the focus, so the control that
        has it keeps it.

    SetChecked() displays a button as pressed. The button does not change that itself: the form does, in its Click or when the setting changes.

    A button can have a text at the right of its picture, with SetText(). When the bar is too narrow for all of them, only the pictures are
        displayed. SetVisible() takes a button away, and SetDropDown() gives it an arrow, for one that opens a menu:

            this->Menu.Show(&this->Tools, this->pViewButton->Area().iX, this->pViewButton->Area().Bottom());
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "Timer.h"
#include "ToolTip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Image;
class ToolBar;

#define TOOLBAR_DEFAULT_HEIGHT		28

class ToolBarButton : public Component {
public:
	void SetEnabled(bool bEnabled);
	bool Enabled(void) { return this->bEnabled; }
	void SetVisible(bool bVisible);
	bool Visible(void) { return this->bVisible; }
	void SetText(const char *sText);			//At the right of the picture, "" for none.
	void SetHint(const char *sHint);
	void SetDropDown(bool bDropDown);			//A small arrow at the right.
	void SetChecked(bool bChecked);				//Displayed as pressed, for something that is on.
	bool Checked(void) { return this->bChecked; }
	Rect Area(void);							//In the bar. Empty when it is not visible.

	EventHandler Click;

private:
	friend class ToolBar;

	ToolBarButton(ToolBar *pBar, const Image *pImage, const char *sHint);
	virtual ~ToolBarButton(void);
	int Width(bool bTexts);

	ToolBar *pBar;
	const Image *pImage;	//NULL: a separator, or the picture is not there.
	char *sHint;			//NULL for a separator.
	char *sText;			//NULL for none.
	bool bEnabled;
	bool bVisible;
	bool bDropDown;
	Rect rArea;				//Of ToolBar::Arrange().
	ToolBarButton *pNext;
	bool bChecked;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedToolBarButton1(void);
	virtual void ReservedToolBarButton2(void);

private:
	void *pReserved[3];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ToolBar : public Control {
public:
	virtual const char *TypeName(void) { return "ToolBar"; }
	ToolBar(void);
	virtual ~ToolBar(void);

	ToolBarButton *Add(const Image *pImage, const char *sHint);	//One of 16 pixels that stays, like that of a Resource.
	template <class TObject> ToolBarButton *Add(const Image *pImage, const char *sHint, TObject *pObject, void (TObject::*pMethod)(Component *))
	{
		ToolBarButton *pButton = this->Add(pImage, sHint);
		pButton->Click.Add(pObject, pMethod);
		return pButton;
	}
	void AddSeparator(void);
	const char *Hint(void);
	Rect PartArea(int iIndex);		//Of a button or a separator, in the bar. Empty if there are not that many.

	EventHandler HintChanged;

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnDescribe(FormDescription *pOut);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);

private:
	friend class ToolBarButton;

	ToolBar(const ToolBar &);
	ToolBar &operator=(const ToolBar &);

	bool Arrange(void);							//Gives each part its rArea. False when the texts do not fit.
	ToolBarButton *ButtonAt(int iX, int iY);	//NULL if there is none, or a separator.
	void SetHot(ToolBarButton *pButton);
	ToolBarButton *Append(ToolBarButton *pButton);

	ToolBarButton *pFirst;
	ToolBarButton *pHot;		//Under the mouse.
	ToolBarButton *pPressed;	//The left button was pressed on it and is still down.
	ToolTip Tip;				//The hint of pHot.
	Timer TipTimer;				//Until it is displayed, and then until it goes away.

	void OnTipTimer(Component *pSender);

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedToolBar1(void);
	virtual void ReservedToolBar2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
