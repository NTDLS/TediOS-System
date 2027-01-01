////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_TOOLBAR_CPP_
#define _FORMS_TOOLBAR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of ToolBar.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../Imaging/Image.h"
#include "Form.h"
#include "FormDescription.h"
#include "ToolBar.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BUTTON_SIZE			24
#define SEPARATOR_WIDTH		9
#define BAR_MARGIN			3
#define DISABLED_OPACITY	80
#define TEXT_GAP			4		//Between the picture and the text.
#define TEXT_END			6		//After the text.
#define ARROW_WIDTH			10
#define TIP_DELAY			500		//Milliseconds that the mouse rests on a button before its hint is displayed,
#define TIP_TIME			8000	//and then how long that stays.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ToolBarButton::ToolBarButton(ToolBar *pBar, const Image *pImage, const char *sHint)
{
	this->pBar = pBar;
	this->pImage = pImage;
	this->sHint = sHint ? (char *)malloc(strlen(sHint) + 1) : NULL;
	if(this->sHint)
	{
		strcpy(this->sHint, sHint);
	}
	this->sText = NULL;
	this->bEnabled = true;
	this->bVisible = true;
	this->bDropDown = false;
	this->bChecked = false;
	this->pNext = NULL;
}

ToolBarButton::~ToolBarButton(void)
{
	free(this->sHint);
	free(this->sText);
}

void ToolBarButton::SetEnabled(bool bEnabled)
{
	if(bEnabled != this->bEnabled)
	{
		this->bEnabled = bEnabled;
		this->pBar->Invalidate();
	}
}

void ToolBarButton::SetVisible(bool bVisible)
{
	if(bVisible != this->bVisible)
	{
		this->bVisible = bVisible;
		this->pBar->Invalidate();
	}
}

void ToolBarButton::SetText(const char *sText)
{
	free(this->sText);
	this->sText = (sText && sText[0]) ? (char *)malloc(strlen(sText) + 1) : NULL;
	if(this->sText)
	{
		strcpy(this->sText, sText);
	}
	this->pBar->Invalidate();
}

void ToolBarButton::SetHint(const char *sHint)
{
	if(!this->sHint)
	{
		return;	//A separator stays one.
	}
	char *sNew = (char *)malloc(strlen(sHint ? sHint : "") + 1);
	if(sNew)
	{
		strcpy(sNew, sHint ? sHint : "");
		free(this->sHint);
		this->sHint = sNew;
	}
}

void ToolBarButton::SetDropDown(bool bDropDown)
{
	this->bDropDown = bDropDown;
	this->pBar->Invalidate();
}

void ToolBarButton::SetChecked(bool bChecked)
{
	if(bChecked != this->bChecked)
	{
		this->bChecked = bChecked;
		this->pBar->Invalidate();
	}
}

Rect ToolBarButton::Area(void)
{
	(void)this->pBar->Arrange();
	return this->rArea;
}

//Of a button, or of a separator that is displayed.
int ToolBarButton::Width(bool bTexts)
{
	if(!this->sHint)
	{
		return SEPARATOR_WIDTH;
	}
	if(this->bDropDown && !this->pImage && !this->sText)
	{
		return ARROW_WIDTH + 4;	//Only the arrow, like that for the recent places of Explore.
	}
	int iWidth = BUTTON_SIZE + (this->bDropDown ? ARROW_WIDTH : 0);
	if(bTexts && this->sText)
	{
		iWidth += TEXT_GAP + Painter::TextWidth(this->sText) + TEXT_END - (BUTTON_SIZE - ICON_SIZE) / 2;
	}
	return iWidth;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ToolBar::ToolBar(void)
{
	this->pFirst = NULL;
	this->pHot = NULL;
	this->pPressed = NULL;
	this->iWidth = 200;
	this->iHeight = TOOLBAR_DEFAULT_HEIGHT;
	this->TipTimer.Tick.Add(this, &ToolBar::OnTipTimer);
}

ToolBar::~ToolBar(void)
{
	while(this->pFirst)
	{
		ToolBarButton *pNext = this->pFirst->pNext;
		delete this->pFirst;
		this->pFirst = pNext;
	}
}

ToolBarButton *ToolBar::Append(ToolBarButton *pButton)
{
	ToolBarButton **ppLast = &this->pFirst;
	while(*ppLast)
	{
		ppLast = &(*ppLast)->pNext;
	}
	*ppLast = pButton;
	this->Invalidate();
	return pButton;
}

ToolBarButton *ToolBar::Add(const Image *pImage, const char *sHint)
{
	return this->Append(new ToolBarButton(this, pImage, sHint));
}

void ToolBar::AddSeparator(void)
{
	(void)this->Append(new ToolBarButton(this, NULL, NULL));
}

const char *ToolBar::Hint(void)
{
	return (this->pHot && this->pHot->sHint) ? this->pHot->sHint : "";
}

//Where everything is: a separator is only displayed between two buttons that are. The texts are left out when they do not all fit.
bool ToolBar::Arrange(void)
{
	bool bTexts = true;
	for(int iTry = 0; iTry < 2; iTry++)
	{
		int iLeft = BAR_MARGIN;
		ToolBarButton *pLine = NULL;	//The separator that waits for a button after it.
		bool bButtons = false;
		for(ToolBarButton *pButton = this->pFirst; pButton; pButton = pButton->pNext)
		{
			pButton->rArea = Rect();
			if(!pButton->sHint)
			{
				pLine = bButtons ? pButton : pLine;
				continue;
			}
			if(!pButton->bVisible)
			{
				continue;
			}
			if(pLine)
			{
				pLine->rArea = Rect(iLeft, (this->iHeight - BUTTON_SIZE) / 2, SEPARATOR_WIDTH, BUTTON_SIZE);
				iLeft += SEPARATOR_WIDTH;
				pLine = NULL;
			}
			pButton->rArea = Rect(iLeft, (this->iHeight - BUTTON_SIZE) / 2, pButton->Width(bTexts), BUTTON_SIZE);
			iLeft += pButton->rArea.iWidth;
			bButtons = true;
		}
		if(iLeft + BAR_MARGIN <= this->iWidth || !bTexts)
		{
			break;
		}
		bTexts = false;
	}
	return bTexts;
}

Rect ToolBar::PartArea(int iIndex)
{
	(void)this->Arrange();
	for(ToolBarButton *pButton = this->pFirst; pButton; pButton = pButton->pNext)
	{
		if(iIndex-- == 0)
		{
			return pButton->rArea;
		}
	}
	return Rect();
}

ToolBarButton *ToolBar::ButtonAt(int iX, int iY)
{
	(void)this->Arrange();
	for(ToolBarButton *pButton = this->pFirst; pButton && iY >= 0 && iY < this->iHeight; pButton = pButton->pNext)
	{
		if(pButton->sHint && iX >= pButton->rArea.iX && iX < pButton->rArea.Right())
		{
			return pButton;
		}
	}
	return NULL;
}

//The hint of the button that the mouse goes to is displayed after a while, or at once when that of another one is.
void ToolBar::SetHot(ToolBarButton *pButton)
{
	if(pButton == this->pHot)
	{
		return;
	}
	const bool bShown = this->Tip.IsShown();
	this->Tip.Hide();
	this->TipTimer.Stop();
	this->pHot = pButton;
	if(pButton)
	{
		this->TipTimer.SetInterval(bShown ? 0 : TIP_DELAY);
		this->TipTimer.Start();
	}
	this->Invalidate();
	this->HintChanged.Raise(this);
}

void ToolBar::OnTipTimer(Component *pSender)
{
	this->TipTimer.Stop();
	if(this->Tip.IsShown())
	{
		this->Tip.Hide();
		return;
	}
	Form *pForm = this->FindForm();
	if(!this->pHot || this->pPressed || !pForm || pForm->IsBusy() || !this->IsShown())
	{
		return;
	}
	this->Tip.Show(this, this->pHot->rArea, this->pHot->sHint);
	this->TipTimer.SetInterval(TIP_TIME);
	this->TipTimer.Start();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//A button is described by its text, else by its hint.
void ToolBar::OnDescribe(FormDescription *pOut)
{
	Control::OnDescribe(pOut);
	(void)this->Arrange();
	for(ToolBarButton *pButton = this->pFirst; pButton; pButton = pButton->pNext)
	{
		if(pButton->sHint && !pButton->rArea.IsEmpty())
		{
			pOut->AddPart(Rect(pButton->rArea.iX, 0, pButton->rArea.iWidth, this->iHeight), pButton->sText ? pButton->sText : pButton->sHint);
		}
	}
}

void ToolBar::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const bool bTexts = this->Arrange();
	for(ToolBarButton *pButton = this->pFirst; pButton; pButton = pButton->pNext)
	{
		const Rect rArea = pButton->rArea;
		if(rArea.IsEmpty())
		{
			continue;
		}
		if(!pButton->sHint)
		{
			pPainter->FillRect(rArea.iX + SEPARATOR_WIDTH / 2, rArea.iY + 2, 1, BUTTON_SIZE - 4, COLOR_BORDER);
			continue;
		}
		const bool bHot = pButton == this->pHot && pButton->bEnabled && (!this->pPressed || this->pPressed == pButton);
		if(pButton->bChecked && !bHot)
		{
			pPainter->FillRect(rArea.iX, rArea.iY, rArea.iWidth, rArea.iHeight, COLOR_BUTTON_PRESSED);
			pPainter->DrawRect(rArea.iX, rArea.iY, rArea.iWidth, rArea.iHeight, COLOR_SELECT);
		}
		if(bHot)
		{
			pPainter->FillRect(rArea.iX, rArea.iY, rArea.iWidth, rArea.iHeight, this->pPressed ? COLOR_BORDER : COLOR_CONTENT);
			pPainter->DrawRect(rArea.iX, rArea.iY, rArea.iWidth, rArea.iHeight, COLOR_SELECT);
		}
		const uint uColor = pButton->bEnabled ? COLOR_TEXT : COLOR_GRAY_TEXT;
		const int iIn = (BUTTON_SIZE - ICON_SIZE) / 2;
		if(pButton->pImage)
		{
			pPainter->DrawImage(Rect(rArea.iX + iIn, rArea.iY + iIn, ICON_SIZE, ICON_SIZE), pButton->pImage, pButton->bEnabled ? 255 : DISABLED_OPACITY);
		}
		if(bTexts && pButton->sText)
		{
			pPainter->DrawText(rArea.iX + iIn + ICON_SIZE + TEXT_GAP, rArea.iY + (BUTTON_SIZE - Painter::LineHeight()) / 2, pButton->sText, uColor);
		}
		if(pButton->bDropDown)
		{
			//A small arrow downwards.
			const int iArrowX = rArea.Right() - ARROW_WIDTH;
			for(int i = 0; i < 4; i++)
			{
				pPainter->FillRect(iArrowX + i, rArea.iY + BUTTON_SIZE / 2 - 2 + i, 7 - 2 * i, 1, uColor);
			}
		}
	}
}

void ToolBar::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->Tip.Hide();
	this->TipTimer.Stop();
	ToolBarButton *pButton = this->ButtonAt(pMouse->iX, pMouse->iY);
	if((pMouse->uChanged & MOUSEBUTTON_LEFT) && pButton && pButton->bEnabled)
	{
		this->pPressed = pButton;
		this->Invalidate();
	}
}

void ToolBar::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT) || !this->pPressed)
	{
		return;
	}
	ToolBarButton *pButton = this->pPressed;
	this->pPressed = NULL;
	this->Invalidate();
	if(this->ButtonAt(pMouse->iX, pMouse->iY) == pButton && pButton->bEnabled)
	{
		pButton->Click.Raise(pButton);
	}
}

void ToolBar::OnMouseMove(const MOUSEEVENT *pMouse)
{
	this->SetHot(this->ButtonAt(pMouse->iX, pMouse->iY));
}

void ToolBar::OnMouseLeave(void)
{
	this->SetHot(NULL);
	Control::OnMouseLeave();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void ToolBar::ReservedToolBar1(void) {}
void ToolBar::ReservedToolBar2(void) {}
void ToolBarButton::ReservedToolBarButton1(void) {}
void ToolBarButton::ReservedToolBarButton2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
