////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_RADIOBUTTON_CPP_
#define _FORMS_RADIOBUTTON_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    RadioButton, see RadioButton.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "RadioButton.h"
#include "FormDescription.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEXT_GAP	5

RadioButton *RadioButton::pFirst;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

RadioButton::RadioButton(void)
{
	this->bChecked = false;
	this->bAutoSize = true;
	this->iHeight = 22;
	this->pNextRadio = pFirst;
	pFirst = this;
	this->SetTabStop(true);
	this->Fit();
}

RadioButton::~RadioButton(void)
{
	RadioButton **ppRadio = &pFirst;
	while(*ppRadio != this)
	{
		ppRadio = &(*ppRadio)->pNextRadio;
	}
	*ppRadio = this->pNextRadio;
}

void RadioButton::SetAutoSize(bool bAutoSize)
{
	this->bAutoSize = bAutoSize;
	this->Fit();
}

void RadioButton::Fit(void)
{
	if(this->bAutoSize)
	{
		this->SetSize(RADIOBUTTON_SIZE + TEXT_GAP + Painter::TextWidth(this->Text()) + 4, this->iHeight);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The group.

bool RadioButton::IsInGroup(RadioButton *pOther)
{
	return this->Parent() && pOther->Parent() == this->Parent();
}

RadioButton *RadioButton::CheckedOne(void)
{
	for(RadioButton *pRadio = pFirst; pRadio; pRadio = pRadio->pNextRadio)
	{
		if(pRadio->bChecked && (pRadio == this || this->IsInGroup(pRadio)))
		{
			return pRadio;
		}
	}
	return NULL;
}

void RadioButton::SetChecked(bool bChecked)
{
	if(bChecked == this->bChecked)
	{
		return;
	}
	RadioButton *pOld = bChecked ? this->CheckedOne() : NULL;
	this->bChecked = bChecked;
	this->Invalidate();
	if(pOld)
	{
		pOld->bChecked = false;
		pOld->Invalidate();
		pOld->CheckedChanged.Raise(pOld);
	}
	this->CheckedChanged.Raise(this);
}

bool RadioButton::IsBefore(RadioButton *pOther)
{
	return this->iY < pOther->iY || (this->iY == pOther->iY && this->iX < pOther->iX);
}

RadioButton *RadioButton::Neighbor(bool bNext)
{
	RadioButton *pClosest = NULL;	//Of those behind it, in this direction.
	RadioButton *pEnd = this;		//The first one from the other end.
	for(RadioButton *pRadio = pFirst; pRadio; pRadio = pRadio->pNextRadio)
	{
		if(pRadio == this || !this->IsInGroup(pRadio) || !pRadio->CanFocus())
		{
			continue;
		}
		if((bNext ? this->IsBefore(pRadio) : pRadio->IsBefore(this)) && (!pClosest || (bNext ? pRadio->IsBefore(pClosest) : pClosest->IsBefore(pRadio))))
		{
			pClosest = pRadio;
		}
		pEnd = (bNext ? pRadio->IsBefore(pEnd) : pEnd->IsBefore(pRadio)) ? pRadio : pEnd;
	}
	return pClosest ? pClosest : pEnd;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void RadioButton::DrawCircle(Painter *pPainter, int iX, int iY, bool bChecked, bool bEnabled, bool bHot, bool bPressed)
{
	const int iMiddle = RADIOBUTTON_SIZE / 2;
	pPainter->FillCircle(iX + iMiddle, iY + iMiddle, iMiddle, bHot ? COLOR_SELECT : bEnabled ? COLOR_CHECK_BORDER : COLOR_BORDER);
	pPainter->FillCircle(iX + iMiddle, iY + iMiddle, iMiddle - 1, bPressed ? COLOR_BUTTON_PRESSED : bHot ? COLOR_BUTTON_HOT : COLOR_CONTENT);
	if(bChecked)
	{
		pPainter->FillCircle(iX + iMiddle, iY + iMiddle, 3, bEnabled ? COLOR_TEXT : COLOR_GRAY_TEXT);
	}
}

void RadioButton::OnDescribe(FormDescription *pOut)
{
	Control::OnDescribe(pOut);
	pOut->AddState(this->bChecked ? "checked" : "unchecked");
}

void RadioButton::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const bool bEnabled = this->Enabled();
	const bool bHot = bEnabled && (this->IsMouseOver() || this->IsPressed());
	DrawCircle(pPainter, 0, (this->iHeight - RADIOBUTTON_SIZE) / 2, this->bChecked, bEnabled, bHot, this->IsPressed());
	const int iTextX = RADIOBUTTON_SIZE + TEXT_GAP;
	const int iTextY = (this->iHeight - Painter::LineHeight()) / 2;
	pPainter->DrawTextFit(iTextX, iTextY, this->Text(), bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT, this->iWidth - iTextX);
	if(this->ShowsFocus())
	{
		pPainter->DrawFocusRect(iTextX - 2, iTextY - 1, Painter::TextWidth(this->Text()) + 4, Painter::LineHeight() + 2, COLOR_TEXT);
	}
}

void RadioButton::OnClick(void)
{
	this->SetChecked(true);
	Control::OnClick();
}

bool RadioButton::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return false;
	}
	switch(pKey->uKey)
	{
		case KEY_SPACE:
			this->PerformClick();
			return true;
		case KEY_ARROWDOWN:
		case KEY_ARROWRIGHT:
		case KEY_ARROWUP:
		case KEY_ARROWLEFT:
		{
			RadioButton *pOther = this->Neighbor(pKey->uKey == KEY_ARROWDOWN || pKey->uKey == KEY_ARROWRIGHT);
			if(pOther != this && pOther->Focus())
			{
				pOther->PerformClick();
			}
			return true;
		}
		default:
			return false;
	}
}

void RadioButton::OnMouseEnter(void)
{
	this->Invalidate();
}

void RadioButton::OnMouseLeave(void)
{
	this->Invalidate();
}

void RadioButton::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Invalidate();
}

void RadioButton::OnFontChanged(void)
{
	this->Fit();
	Control::OnFontChanged();
}

void RadioButton::OnTextChanged(void)
{
	this->Fit();
	this->Invalidate();
	Control::OnTextChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void RadioButton::ReservedRadioButton1(void) {}
void RadioButton::ReservedRadioButton2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
