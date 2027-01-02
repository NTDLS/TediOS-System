///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TOOLBUTTON_CPP_
#define _FORMS_TOOLBUTTON_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ToolButton.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "ToolButton.h"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ToolButton::ToolButton(void)
{
	this->iWidth = 64;
	this->iHeight = 69;
	this->pImage = NULL;
	this->pDisabledImage = NULL;
	this->iFaceSize = 50;
	this->bOnFace = false;
}

void ToolButton::SetImage(const Image *pImage)
{
	this->pImage = pImage;
	this->Invalidate();
}

void ToolButton::SetDisabledImage(const Image *pImage)
{
	this->pDisabledImage = pImage;
	this->Invalidate();
}

void ToolButton::SetFaceSize(int iSize)
{
	this->iFaceSize = iSize;
	this->Invalidate();
}

void ToolButton::OnPaint(Painter *pPainter)
{
	const bool bEnabled = this->Enabled();
	const Image *pPicture = (bEnabled || !this->pDisabledImage) ? this->pImage : this->pDisabledImage;
	const int iLeft = this->FaceLeft();
	const int iSize = this->iFaceSize;

	Control::OnPaint(pPainter);

	//Sunken while the mouse is over it.
	if(bEnabled && this->IsMouseOver())
	{
		pPainter->FillRect(iLeft, 0, iSize, 2, COLOR_BORDER);
		pPainter->FillRect(iLeft, 0, 2, iSize, COLOR_BORDER);
		pPainter->FillRect(iLeft, iSize - 2, iSize, 2, COLOR_CONTENT);
		pPainter->FillRect(iLeft + iSize - 2, 0, 2, iSize, COLOR_CONTENT);
	}
	if(pPicture)
	{
		pPainter->DrawImage(iLeft + (iSize - pPicture->Width()) / 2, (iSize - pPicture->Height()) / 2, pPicture);
	}
	pPainter->DrawTextAligned(Rect(0, iSize + 1, this->iWidth, this->iHeight - iSize - 1), this->Text(),
		bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT, TEXTALIGN_CENTER);
}

void ToolButton::OnMouseEnter(void)
{
	this->Invalidate();
}

void ToolButton::OnMouseLeave(void)
{
	this->Invalidate();
}

void ToolButton::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->bOnFace = pMouse->iX >= this->FaceLeft() && pMouse->iX < this->FaceLeft() + this->iFaceSize && pMouse->iY < this->iFaceSize;
	this->Invalidate();
}

void ToolButton::OnMouseUp(const MOUSEEVENT *pMouse)
{
	this->Invalidate();
}

void ToolButton::OnClick(void)
{
	if(this->bOnFace)
	{
		this->bOnFace = false;
		Control::OnClick();
	}
}

void ToolButton::ReservedToolButton1(void)
{
}

void ToolButton::ReservedToolButton2(void)
{
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
