////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_SELECTIONBOX_CPP_
#define _FORMS_SELECTIONBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of SelectionBox.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SelectionBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BOX_DISTANCE	4		//Pixels that the mouse moves before it is a box.
#define BOX_OPACITY		72		//Of 255.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SelectionBox::SelectionBox(void)
{
	this->bPressed = false;
	this->bBox = false;
	this->bAdds = false;
	this->iStartX = this->iStartY = 0;
	this->iEndX = this->iEndY = 0;
}

void SelectionBox::Press(int iX, int iY, bool bAdds)
{
	this->bPressed = true;
	this->bBox = false;
	this->bAdds = bAdds;
	this->iStartX = this->iEndX = iX;
	this->iStartY = this->iEndY = iY;
}

bool SelectionBox::Move(int iX, int iY)
{
	if(this->bPressed)
	{
		const int iWide = iX - this->iStartX;
		const int iHigh = iY - this->iStartY;
		this->bBox = this->bBox || iWide * iWide + iHigh * iHigh >= BOX_DISTANCE * BOX_DISTANCE;
		this->iEndX = iX;
		this->iEndY = iY;
	}
	return this->bBox;
}

void SelectionBox::End(void)
{
	this->bPressed = false;
	this->bBox = false;
}

Rect SelectionBox::Area(void)
{
	if(!this->bBox)
	{
		return Rect();
	}
	const int iLeft = (this->iStartX < this->iEndX) ? this->iStartX : this->iEndX;
	const int iTop = (this->iStartY < this->iEndY) ? this->iStartY : this->iEndY;
	return Rect(iLeft, iTop, this->iStartX + this->iEndX - 2 * iLeft + 1, this->iStartY + this->iEndY - 2 * iTop + 1);
}

//With Ctrl, an item that was selected already is taken out by the box.
bool SelectionBox::Selects(const Rect &rItem, bool bBefore)
{
	const bool bInside = !this->Area().Intersect(rItem).IsEmpty();
	return this->bAdds ? bInside != bBefore : bInside;
}

void SelectionBox::Paint(Painter *pPainter, int iScrolled)
{
	const Rect rArea = this->Area().Offset(0, -iScrolled);
	if(!rArea.IsEmpty())
	{
		pPainter->BlendRect(rArea, COLOR_SELECT, BOX_OPACITY);
		pPainter->DrawRect(rArea, COLOR_SELECT);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
