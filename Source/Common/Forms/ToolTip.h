////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TOOLTIP_H_
#define _FORMS_TOOLTIP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ToolTip: a line of text in a small box below a part of a control, like what a button of a ToolBar does. It takes neither the keys nor the
        mouse:

            this->Tip.Show(this, Rect(3, 2, 24, 24), "Save (Ctrl+S)");	//The part, in the control.
            this->Tip.Hide();
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Painter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

class Control;
class ToolTipPopup;

class ToolTip {
public:
	ToolTip(void);
	~ToolTip(void);

	void Show(Control *pControl, const Rect &rPart, const char *sText);	//Above the part when there is no room below. Nothing for "".
	void Hide(void);
	bool IsShown(void);

private:
	ToolTip(const ToolTip &);
	ToolTip &operator=(const ToolTip &);

	ToolTipPopup *pPopup;	//Made when it is displayed the first time.

private:
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
