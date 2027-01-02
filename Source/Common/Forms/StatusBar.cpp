////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_STATUSBAR_CPP_
#define _FORMS_STATUSBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    StatusBar, see StatusBar.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "Form.h"
#include "StatusBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define RIGHT_MARGIN	4
#define GRIP_SIZE		16		//Of the square of the size grip. Also in Form.cpp.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Is the bar in the bottom right corner of a form that can be resized now? Form::HitTest() does the resizing.
static bool HasGrip(StatusBar *pBar)
{
	Form *pForm = pBar->FindForm();
	return pForm && pForm->BorderStyle() == FORMBORDER_SIZABLE && pForm->FormState() != FORMSTATE_MAXIMIZED
		&& pBar->Left() + pBar->Width() == pForm->ClientWidth() && pBar->Top() + pBar->Height() == pForm->ClientHeight();
}

//Where the last panel ends, from the right.
static int RightMargin(StatusBar *pBar)
{
	return HasGrip(pBar) ? GRIP_SIZE : RIGHT_MARGIN;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

StatusBar::StatusBar(void)
{
	this->iPanelCount = 0;
	this->iHeight = STATUSBAR_HEIGHT;
	this->SetBackColor(COLOR_FACE);
}

StatusBar::~StatusBar(void)
{
	for(int iPanel = 0; iPanel < this->iPanelCount; iPanel++)
	{
		free(this->sPanelTexts[iPanel]);
	}
}

int StatusBar::AddPanel(int iWidth)
{
	if(this->iPanelCount >= STATUSBAR_MAX_PANELS)
	{
		return -1;
	}
	this->iPanelWidths[this->iPanelCount] = iWidth;
	this->sPanelTexts[this->iPanelCount] = NULL;
	this->Invalidate();
	return this->iPanelCount++;
}

void StatusBar::SetPanelWidth(int iPanel, int iWidth)
{
	if(iPanel >= 0 && iPanel < this->iPanelCount && this->iPanelWidths[iPanel] != iWidth)
	{
		this->iPanelWidths[iPanel] = iWidth;
		this->Invalidate();
	}
}

void StatusBar::SetPanelText(int iPanel, const char *sText)
{
	if(iPanel < 0 || iPanel >= this->iPanelCount)
	{
		return;
	}
	sText = sText ? sText : "";
	if(this->sPanelTexts[iPanel] && strcmp(this->sPanelTexts[iPanel], sText) == 0)
	{
		return;
	}
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
		free(this->sPanelTexts[iPanel]);
		this->sPanelTexts[iPanel] = sCopy;
		this->Invalidate();
	}
}

Rect StatusBar::PanelArea(int iPanel)
{
	int iLeft = this->iWidth - RightMargin(this);
	for(int iOther = iPanel; iOther >= 0 && iOther < this->iPanelCount; iOther++)
	{
		iLeft -= this->iPanelWidths[iOther];
	}
	return (iPanel >= 0 && iPanel < this->iPanelCount) ? Rect(iLeft, 0, this->iPanelWidths[iPanel], this->iHeight) : Rect();
}

const char *StatusBar::PanelText(int iPanel)
{
	return (iPanel >= 0 && iPanel < this->iPanelCount && this->sPanelTexts[iPanel]) ? this->sPanelTexts[iPanel] : "";
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void StatusBar::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	pPainter->FillRect(0, 0, this->iWidth, 1, COLOR_BORDER);
	const int iTextY = (this->iHeight - Painter::LineHeight()) / 2 + 1;
	int iRight = this->iWidth - RightMargin(this);
	for(int iPanel = this->iPanelCount - 1; iPanel >= 0; iPanel--)
	{
		const int iLeft = iRight - this->iPanelWidths[iPanel];
		pPainter->FillRect(iLeft, 4, 1, this->iHeight - 7, COLOR_BORDER);
		pPainter->DrawTextFit(iLeft + 6, iTextY, this->PanelText(iPanel), this->ForeColor(), this->iPanelWidths[iPanel] - 8);
		iRight = iLeft;
	}
	pPainter->DrawTextFit(6, iTextY, this->Text(), this->ForeColor(), iRight - 10);
	if(HasGrip(this))
	{
		//Three rows of dots, a triangle in the corner.
		for(int iRow = 0; iRow < 3; iRow++)
		{
			for(int iColumn = 2 - iRow; iColumn < 3; iColumn++)
			{
				pPainter->FillRect(this->iWidth - 12 + iColumn * 4, this->iHeight - 12 + iRow * 4, 2, 2, COLOR_BORDER);
			}
		}
	}
}

void StatusBar::OnTextChanged(void)
{
	this->Invalidate();
	Control::OnTextChanged();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void StatusBar::ReservedStatusBar1(void) {}
void StatusBar::ReservedStatusBar2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
