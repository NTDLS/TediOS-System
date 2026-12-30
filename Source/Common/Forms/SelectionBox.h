////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SELECTIONBOX_H_
#define _FORMS_SELECTIONBOX_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SelectionBox: the rectangle that the user drags with the mouse around items to select them. A control that displays items has one as a
        member, and calls Press() when the left button goes down where there is no item, Move() while it is down and End() when it is released.
        It becomes a box after a few pixels, before that it is only a click.

            if(this->Box.Move(pMouse->iX, pMouse->iY + iScrolled))
            {
                ... select the items that are in Box.Area(), and draw the control again.
            }

    A control that scrolls gives it positions in all of what it displays, so that the box keeps its first corner.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Painter.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class SelectionBox {
public:
	SelectionBox(void);

	void Press(int iX, int iY, bool bAdds);	//With bAdds, what was selected before stays: Ctrl or Shift is down.
	bool Move(int iX, int iY);				//True if it is a box now.
	void End(void);

	bool IsPressed(void) { return this->bPressed; }
	bool IsBox(void) { return this->bBox; }
	bool Adds(void) { return this->bAdds; }
	Rect Area(void);						//Empty when it is no box.
	bool Selects(const Rect &rItem, bool bBefore);	//Should this item be selected now? bBefore is whether it was when the button was pressed.
	void Paint(Painter *pPainter, int iScrolled = 0);	//After the items. iScrolled is how far they are scrolled down.

private:
	bool bPressed;
	bool bBox;
	bool bAdds;
	int iStartX;
	int iStartY;
	int iEndX;
	int iEndY;

private:
	void *pReserved[2];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
