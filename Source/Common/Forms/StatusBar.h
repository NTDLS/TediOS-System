////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_STATUSBAR_H_
#define _FORMS_STATUSBAR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    StatusBar: a line at the bottom of a form, see Form::SetStatusBar(). Its text is at the left, and panels of a fixed
        width are at the right, in the order they were added:

            this->Status.SetText("Ready");
            this->iLinePanel = this->Status.AddPanel(120);
            this->Status.SetPanelText(this->iLinePanel, "Line 1");

        In the bottom right corner of a form that can be resized, it has a size grip: dragging it resizes the form. Not while
        the form is maximized.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define STATUSBAR_HEIGHT		22
#define STATUSBAR_MAX_PANELS	6

class StatusBar : public Control {
public:
	virtual const char *TypeName(void) { return "StatusBar"; }
	StatusBar(void);
	virtual ~StatusBar(void);

	int AddPanel(int iWidth);		//Returns its index, -1 if there are too many.
	void SetPanelWidth(int iPanel, int iWidth);	//Like when the form was resized.
	void SetPanelText(int iPanel, const char *sText);
	const char *PanelText(int iPanel);
	Rect PanelArea(int iPanel);		//In the bar. Empty if there is no such panel.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnTextChanged(void);

private:
	int iPanelCount;
	int iPanelWidths[STATUSBAR_MAX_PANELS];
	char *sPanelTexts[STATUSBAR_MAX_PANELS];

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedStatusBar1(void);
	virtual void ReservedStatusBar2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
