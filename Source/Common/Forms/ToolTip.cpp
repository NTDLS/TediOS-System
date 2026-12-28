////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TOOLTIP_CPP_
#define _FORMS_TOOLTIP_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ToolTip.h: a form without a frame, on top of the others, that can not be activated.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "Application.h"
#include "Form.h"
#include "ToolTip.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TIP_PADDING_X		6
#define TIP_PADDING_Y		4
#define TIP_DISTANCE		3	//Between the part and the box.

////////////////////////////////////////////////////////////////////////////////////////////////////////

class ToolTipPopup : public Form {
public:
	ToolTipPopup(void)
	{
		this->SetBorderStyle(FORMBORDER_NONE);
		this->SetShowInTaskbar(false);
		this->SetLayer(FORM_TOPMOST);
		this->SetCanActivate(false);
		this->SetMinimumSize(1, 1);
	}

protected:
	virtual void OnPaint(Painter *pPainter)
	{
		pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_CONTENT);
		pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
		pPainter->DrawText(TIP_PADDING_X, TIP_PADDING_Y, this->Text(), COLOR_TEXT);
	}
};

////////////////////////////////////////////////////////////////////////////////////////////////////////

ToolTip::ToolTip(void)
{
	this->pPopup = NULL;
}

ToolTip::~ToolTip(void)
{
	delete this->pPopup;
}

//Places the box on the screen, and opens its form. It is made again for each text, which gives it its size.
void ToolTip::Show(Control *pControl, const Rect &rPart, const char *sText)
{
	this->Hide();
	Form *pOwner = pControl ? pControl->FindForm() : NULL;
	if(!pOwner || !pOwner->IsOpen() || !sText || !sText[0])
	{
		return;
	}
	if(!this->pPopup)
	{
		this->pPopup = new ToolTipPopup();
	}
	this->pPopup->SetText(sText);

	const int iWidth = Painter::TextWidth(sText) + 2 * TIP_PADDING_X;
	const int iHeight = Painter::LineHeight() + 2 * TIP_PADDING_Y;
	const int iTopOfControl = pOwner->Top() + pControl->FormY();
	int iLeft = pOwner->Left() + pControl->FormX() + rPart.iX;
	int iTop = iTopOfControl + rPart.Bottom() + TIP_DISTANCE;
	if(iLeft + iWidth > Application::DesktopWidth())
	{
		iLeft = Application::DesktopWidth() - iWidth;
	}
	if(iTop + iHeight > Application::WorkArea().Bottom())
	{
		iTop = iTopOfControl + rPart.iY - TIP_DISTANCE - iHeight;
	}
	this->pPopup->SetBounds((iLeft < 0) ? 0 : iLeft, (iTop < 0) ? 0 : iTop, iWidth, iHeight);
	(void)this->pPopup->Show();
}

void ToolTip::Hide(void)
{
	if(this->IsShown())
	{
		this->pPopup->Close();
	}
}

bool ToolTip::IsShown(void)
{
	return this->pPopup && this->pPopup->IsOpen();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
