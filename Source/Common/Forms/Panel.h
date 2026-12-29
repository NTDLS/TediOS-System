////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_PANEL_H_
#define _FORMS_PANEL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Panel: holds other controls, which move with it and are anchored to it. With a border, or a title like a group box.
        Hiding or disabling it hides or disables them all.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PANELBORDER_NONE	0
#define PANELBORDER_LINE	1
#define PANELBORDER_GROUP	2	//A line with the text at the top, like a group box.

class Panel : public Control {
public:
	virtual const char *TypeName(void) { return "Panel"; }
	Panel(void);

	void SetBorderStyle(uint uBorder) { this->uBorder = uBorder; this->Invalidate(); }	//PANELBORDER_*
	virtual Rect ClientRect(void);

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnTextChanged(void);

private:
	uint uBorder;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedPanel1(void);
	virtual void ReservedPanel2(void);

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
