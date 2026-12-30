////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_RADIOBUTTON_H_
#define _FORMS_RADIOBUTTON_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RadioButton: a circle with a text. Of all that are on the same parent only one is checked: a click on another one unchecks it. A second group is on a
        Panel of its own. CheckedChanged tells when it changed, also for the one that is not checked any more.

            this->Small.SetText("Small");
            this->Large.SetText("Large");
            this->Small.SetChecked(true);
            this->Small.CheckedChanged.Add(this, &MainForm::OnSize);
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RADIOBUTTON_SIZE	15

class RadioButton : public Control {
public:
	virtual const char *TypeName(void) { return "RadioButton"; }
	RadioButton(void);
	virtual ~RadioButton(void);

	void SetChecked(bool bChecked);			//true unchecks the others of the group.
	bool Checked(void) { return this->bChecked; }
	RadioButton *CheckedOne(void);			//Of its group, NULL if there is none.
	void SetAutoSize(bool bAutoSize);		//As wide as its text, the default.

	//Only the circle, RADIOBUTTON_SIZE wide and high, for other controls that have them.
	static void DrawCircle(Painter *pPainter, int iX, int iY, bool bChecked, bool bEnabled, bool bHot = false, bool bPressed = false);

	EventHandler CheckedChanged;

protected:
	virtual void OnDescribe(FormDescription *pOut);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnClick(void);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnMouseEnter(void);
	virtual void OnMouseLeave(void);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnTextChanged(void);
	virtual void OnFontChanged(void);

private:
	RadioButton(const RadioButton &);
	RadioButton &operator=(const RadioButton &);

	void Fit(void);
	bool IsInGroup(RadioButton *pOther);	//On the same parent.
	bool IsBefore(RadioButton *pOther);		//It is above it, or at the left of it.
	RadioButton *Neighbor(bool bNext);		//The next or previous one that can be chosen, around the ends. This one if it is alone.

	static RadioButton *pFirst;				//All of the application: Parent() says which are a group.
	RadioButton *pNextRadio;
	bool bChecked;
	bool bAutoSize;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedRadioButton1(void);
	virtual void ReservedRadioButton2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
