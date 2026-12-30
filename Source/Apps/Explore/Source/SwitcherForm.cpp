////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _DESKTOP_SWITCHERFORM_CPP_
#define _DESKTOP_SWITCHERFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The carousel of Alt+Tab, see SwitcherForm.h.

    A card beside the middle is turned around its vertical axis and further away, so each of its columns has another height. DrawCard() finds for each
        column of the screen which column of the picture is there, and how far away that is. Below it is a weak reflection.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "SwitcherForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TURN_TIME			15			//Milliseconds between two steps of the animation.
#define TURN_SPEED			0.28f		//The part of what is left that a step moves.
#define TITLE_ROOM			44
#define CARDS_VISIBLE		3.5f		//At each side of the middle.
#define CARD_ANGLE			0.85f		//Of the ones beside the middle, in radians.
#define EYE_DISTANCE		900.0f		//In pixels.
#define CARD_DEPTH			180.0f		//How much further away each next card is.
#define REFLECTION			5			//Its height is this part of the card: 1 / 5.
#define REFLECTION_ALPHA	70			//At its top, of 256.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static float Absolute(float fValue)
{
	return (fValue < 0) ? -fValue : fValue;
}

//The first parts of their series, exact enough for less than one radian.
static float Sine(float fAngle)
{
	const float fSquare = fAngle * fAngle;
	return fAngle * (1.0f - fSquare / 6.0f + fSquare * fSquare / 120.0f);
}

static float Cosine(float fAngle)
{
	const float fSquare = fAngle * fAngle;
	return 1.0f - fSquare / 2.0f + fSquare * fSquare / 24.0f;
}

//uAlpha 256 is all uFront.
static uint Mix(uint uBack, uint uFront, uint uAlpha)
{
	const uint uOdd = ((uBack & 0x00FF00FF) * (256 - uAlpha) + (uFront & 0x00FF00FF) * uAlpha) >> 8;
	const uint uGreen = ((uBack & 0x0000FF00) * (256 - uAlpha) + (uFront & 0x0000FF00) * uAlpha) >> 8;
	return (uOdd & 0x00FF00FF) | (uGreen & 0x0000FF00);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SwitcherForm::SwitcherForm(void)
{
	this->uCards = 0;
	this->iTarget = 0;
	this->fPosition = 0;
	this->SetText("Switcher");
	this->SetBorderStyle(FORMBORDER_NONE);
	this->SetLayer(FORM_TOPMOST);
	this->SetShowInTaskbar(false);
	this->SetCanActivate(false);
	this->SetMinimumSize(1, 1);
	this->Turner.SetInterval(TURN_TIME);
	this->Turner.Tick.Add(this, &SwitcherForm::OnTurn);
}

bool SwitcherForm::HandleKey(const KEYPRESS *pKey)
{
	const bool bBack = (pKey->uModifiers & KEYMOD_SHIFT) != 0;
	const bool bTab = pKey->uKey == KEY_TAB && (pKey->uModifiers & KEYMOD_ALT);
	if(!this->IsOpen())
	{
		if(bTab)
		{
			this->Open(bBack);
		}
		return bTab || pKey->uKey == KEY_ALT;
	}
	switch(pKey->uKey)
	{
		case KEY_TAB: this->Turn(bBack ? -1 : 1); break;
		case KEY_ARROWRIGHT: this->Turn(1); break;
		case KEY_ARROWLEFT: this->Turn(-1); break;
		case KEY_ESCAPE: this->Close(); break;
		case KEY_RETURN:
		case KEY_ALT: this->Choose(this->Chosen()); break; //Alt was released.
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The ones that are displayed from the top down, then the minimized ones: the second one is the one that was used before.
bool SwitcherForm::FindForms(bool *pCurrent)
{
	SYSFORMINFO *pForms = (SYSFORMINFO *)malloc(2 * SWITCHER_MAX_FORMS * sizeof(SYSFORMINFO));
	if(!pForms)
	{
		return false;
	}
	uint uCount = Desktop::List(pForms, 2 * SWITCHER_MAX_FORMS);
	uCount = (uCount > 2 * SWITCHER_MAX_FORMS) ? 2 * SWITCHER_MAX_FORMS : uCount;
	uint uActive = 0;	//The process. A dialog of the form can have the keys instead of the form.
	uint uFirst = 0;
	this->uCards = 0;
	for(uint uRound = 0; uRound < 2; uRound++)
	{
		for(uint uIndex = 0; uIndex < uCount; uIndex++)
		{
			const SYSFORMINFO *pInfo = &pForms[uIndex];
			uActive = (pInfo->bActive && !(pInfo->uFlags & FORM_BOTTOM)) ? pInfo->uProcessId : uActive;
			//Without a button on the taskbar: only the ones of Desktop itself, like the preferences. Others are dialogs of a form that is in it.
			const bool bDialog = (pInfo->uFlags & FORM_NOTASKBAR) && pInfo->uProcessId != GetProcessId();
			if(bDialog || (pInfo->uFlags & (FORM_BOTTOM | FORM_TOPMOST)) || pInfo->uState == FORMSTATE_HIDDEN
				|| (pInfo->uState == FORMSTATE_MINIMIZED) != (uRound == 1) || this->uCards == SWITCHER_MAX_FORMS)
			{
				continue;
			}
			uFirst = this->uCards ? uFirst : pInfo->uProcessId;
			CARD *pCard = &this->Cards[this->uCards++];
			pCard->uForm = pInfo->uForm;
			strcpy(pCard->sTitle, pInfo->sTitle);
			pCard->rShown = Rect();
			if(!pInfo->uIcon || !pCard->Icon.Create(FORM_ICON_SIZE, FORM_ICON_SIZE) || !Desktop::GetIcon(pInfo->uForm, pCard->Icon.Pixels()))
			{
				pCard->Icon.Clear();
			}
			this->MakePicture(pCard, pInfo);
		}
	}
	*pCurrent = this->uCards && uActive == uFirst;
	free(pForms);
	return this->uCards > 0;
}

//As large as the card in the middle, each pixel the average of the ones of the form that it stands for.
void SwitcherForm::MakePicture(CARD *pCard, const SYSFORMINFO *pInfo)
{
	const int iFromWidth = (int)pInfo->uWidth;
	const int iFromHeight = (int)pInfo->uHeight;
	const int iMostWidth = this->iWidth * 2 / 5;
	const int iMostHeight = (this->iHeight - TITLE_ROOM) * 3 / 4;
	int iWide = (iFromWidth < iMostWidth) ? iFromWidth : iMostWidth;
	int iHigh = iFromHeight * iWide / iFromWidth;
	if(iHigh > iMostHeight)
	{
		iHigh = iMostHeight;
		iWide = iFromWidth * iHigh / iFromHeight;
	}
	pCard->iWidth = (iWide > 1) ? iWide : 1;
	pCard->iHeight = (iHigh > 1) ? iHigh : 1;
	pCard->Picture.Clear();

	uint *pFrom = (uint *)malloc(iFromWidth * iFromHeight * sizeof(uint));
	if(pFrom && Desktop::Capture(pInfo->uForm, pFrom, iFromWidth, iFromHeight) && pCard->Picture.Create(pCard->iWidth, pCard->iHeight))
	{
		uint *pOut = pCard->Picture.Pixels();
		for(int iY = 0; iY < pCard->iHeight; iY++)
		{
			const int iTop = iY * iFromHeight / pCard->iHeight;
			const int iBottom = (iY + 1) * iFromHeight / pCard->iHeight;
			for(int iX = 0; iX < pCard->iWidth; iX++)
			{
				const int iLeft = iX * iFromWidth / pCard->iWidth;
				const int iRight = (iX + 1) * iFromWidth / pCard->iWidth;
				uint uRed = 0;
				uint uGreen = 0;
				uint uBlue = 0;
				for(int iLine = iTop; iLine < iBottom; iLine++)
				{
					for(int iColumn = iLeft; iColumn < iRight; iColumn++)
					{
						const uint uColor = pFrom[iLine * iFromWidth + iColumn];
						uRed += (uColor >> 16) & 0xFF;
						uGreen += (uColor >> 8) & 0xFF;
						uBlue += uColor & 0xFF;
					}
				}
				const uint uPixels = (uint)((iBottom - iTop) * (iRight - iLeft));
				*pOut++ = uPixels ? ((uRed / uPixels) << 16) | ((uGreen / uPixels) << 8) | (uBlue / uPixels) : 0;
			}
		}
	}
	free(pFrom);
}

void SwitcherForm::Open(bool bBack)
{
	const int iWide = Application::DesktopWidth() * 17 / 20;
	const int iHigh = Application::DesktopHeight() / 2;
	this->SetBounds((Application::DesktopWidth() - iWide) / 2, (Application::DesktopHeight() - iHigh) / 2, iWide, iHigh);
	bool bCurrent;
	if(!this->FindForms(&bCurrent) || !this->Canvas.Create(iWide, iHigh))
	{
		this->OnClosed();
		return;
	}
	this->iTarget = 0;
	this->fPosition = 0;
	(void)this->Show();
	this->Turn(bBack ? -1 : bCurrent ? 1 : 0);
}

//The memory of the pictures is only needed while it is open.
void SwitcherForm::OnClosed(void)
{
	this->Turner.Stop();
	for(uint uCard = 0; uCard < this->uCards; uCard++)
	{
		this->Cards[uCard].Picture.Clear();
	}
	this->uCards = 0;
	this->Canvas.Clear();
	Form::OnClosed();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint SwitcherForm::Chosen(void)
{
	const int iCount = (int)this->uCards;
	return iCount ? (uint)(((this->iTarget % iCount) + iCount) % iCount) : 0;
}

void SwitcherForm::Turn(int iCards)
{
	this->iTarget += iCards;
	this->Invalidate();
	this->Turner.Start();
}

void SwitcherForm::OnTurn(Component *pSender)
{
	const float fLeft = (float)this->iTarget - this->fPosition;
	this->fPosition += fLeft * TURN_SPEED;
	if(Absolute(fLeft) < 0.01f)
	{
		this->fPosition = (float)this->iTarget;
		this->Turner.Stop();
	}
	this->Invalidate();
}

void SwitcherForm::Choose(uint uCard)
{
	const uint uForm = (uCard < this->uCards) ? this->Cards[uCard].uForm : 0;
	this->Close();
	if(uForm)
	{
		Desktop::Activate(uForm); //A minimized one is displayed again.
	}
}

void SwitcherForm::OnMouseDown(const MOUSEEVENT *pMouse)
{
	//The one nearest to the middle is in front of the others.
	int iFound = -1;
	for(uint uCard = 0; uCard < this->uCards && (pMouse->uChanged & MOUSEBUTTON_LEFT); uCard++)
	{
		if(this->Cards[uCard].rShown.Contains(pMouse->iX, pMouse->iY)
			&& (iFound < 0 || Absolute(this->DistanceOf(uCard)) < Absolute(this->DistanceOf((uint)iFound))))
		{
			iFound = (int)uCard;
		}
	}
	if(iFound >= 0)
	{
		this->Choose((uint)iFound);
	}
}

bool SwitcherForm::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	this->Turn((pMouse->iWheel > 0) ? 1 : -1);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The shorter way around.
float SwitcherForm::DistanceOf(uint uCard)
{
	const float fCount = (float)this->uCards;
	float fDistance = (float)uCard - this->fPosition;
	while(fDistance > fCount / 2)
	{
		fDistance -= fCount;
	}
	while(fDistance <= -fCount / 2)
	{
		fDistance += fCount;
	}
	return fDistance;
}

void SwitcherForm::DrawCard(CARD *pCard, float fDistance)
{
	const float fAway = Absolute(fDistance);
	const float fTurned = (fAway < 1.0f) ? fAway : 1.0f;
	const float fSide = (fDistance < 0) ? -1.0f : 1.0f;
	const float fSine = Sine(CARD_ANGLE * fTurned) * -fSide;		//The outer edge is nearer than the inner one.
	const float fCosine = Cosine(CARD_ANGLE * fTurned);
	const float fDepth = EYE_DISTANCE + CARD_DEPTH * fAway;
	const float fMiddle = (float)this->iWidth / 2 + fSide * (float)this->iWidth * (0.30f * fTurned + 0.10f * (fAway - fTurned));
	const float fBase = (float)(this->iHeight - TITLE_ROOM) * 0.44f;
	const uint uBack = Theme::Color(COLOR_TASKBAR);
	//The ones at the end of the row disappear slowly, and the ones that are not chosen are darker.
	const float fLight = (fAway < 1.0f) ? 1.0f - 0.35f * fAway : 0.65f * (CARDS_VISIBLE - fAway) / (CARDS_VISIBLE - 1.0f);
	const uint uLight = (uint)(256.0f * fLight);
	const uint *pPicture = pCard->Picture.Pixels();
	pCard->rShown = Rect();
	if(!pPicture || fAway >= CARDS_VISIBLE)
	{
		return;
	}

	const float fHalf = (float)pCard->iWidth / 2;
	const int iFirst = (int)(fMiddle - fHalf);
	const int iLast = (int)(fMiddle + fHalf) + 1;
	for(int iX = (iFirst > 0) ? iFirst : 0; iX <= iLast && iX < this->iWidth; iX++)
	{
		//Where the line from the eye through this column meets the card.
		const float fX = (float)iX + 0.5f - fMiddle;
		const float fOnCard = fX * fDepth / (EYE_DISTANCE * fCosine - fX * fSine);
		const int iFrom = (int)(fOnCard + fHalf);
		if(fOnCard < -fHalf || iFrom >= pCard->iWidth)
		{
			continue;
		}
		const float fScale = EYE_DISTANCE / (fDepth + fOnCard * fSine);
		const float fHigh = (float)pCard->iHeight * fScale;
		const int iTop = (int)(fBase - fHigh / 2);
		const int iBottom = (int)(fBase + fHigh / 2);
		const uint uStep = (uint)(65536.0f / fScale);
		const uint *pColumn = pPicture + iFrom;
		uint *pOut = this->Canvas.Pixels() + iX;
		uint uFrom = uStep / 2;
		for(int iY = iTop; iY < iBottom; iY++, uFrom += uStep)
		{
			const int iLine = (int)(uFrom >> 16);
			if(iY >= 0 && iY < this->iHeight && iLine < pCard->iHeight)
			{
				pOut[iY * this->iWidth] = Mix(uBack, pColumn[iLine * pCard->iWidth], uLight);
			}
		}
		const int iReflection = (iBottom - iTop) / REFLECTION;
		uFrom = uStep / 2;
		for(int iY = 0; iY < iReflection; iY++, uFrom += uStep)
		{
			const int iLine = pCard->iHeight - 1 - (int)(uFrom >> 16);
			if(iBottom + 1 + iY < this->iHeight && iLine >= 0)
			{
				uint *pPixel = &pOut[(iBottom + 1 + iY) * this->iWidth];
				*pPixel = Mix(*pPixel, pColumn[iLine * pCard->iWidth], (uint)((iReflection - iY) * REFLECTION_ALPHA / iReflection) * uLight / 256);
			}
		}
		pCard->rShown = pCard->rShown.Union(Rect(iX, iTop, 1, iBottom - iTop));
	}
}

void SwitcherForm::OnPaint(Painter *pPainter)
{
	uint *pPixels = this->Canvas.Pixels();
	if(!pPixels || !this->uCards || this->Canvas.Width() != this->iWidth || this->Canvas.Height() != this->iHeight)
	{
		pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_TASKBAR);
		return;
	}
	const uint uBack = Theme::Color(COLOR_TASKBAR);
	for(int iPixel = 0; iPixel < this->iWidth * this->iHeight; iPixel++)
	{
		pPixels[iPixel] = uBack;
	}
	//The furthest first. There are few cards, so each time the next one is looked for.
	bool bDrawn[SWITCHER_MAX_FORMS];
	memset(bDrawn, 0, sizeof(bDrawn));
	for(uint uRound = 0; uRound < this->uCards; uRound++)
	{
		int iNext = -1;
		for(uint uCard = 0; uCard < this->uCards; uCard++)
		{
			if(!bDrawn[uCard] && (iNext < 0 || Absolute(this->DistanceOf(uCard)) > Absolute(this->DistanceOf((uint)iNext))))
			{
				iNext = (int)uCard;
			}
		}
		bDrawn[iNext] = true;
		this->DrawCard(&this->Cards[iNext], this->DistanceOf((uint)iNext));
	}
	pPainter->DrawPixels(Rect(0, 0, this->iWidth, this->iHeight), pPixels, this->iWidth, this->iHeight);

	const CARD *pChosen = &this->Cards[this->Chosen()];
	if(this->fPosition == (float)this->iTarget && !pChosen->rShown.IsEmpty())
	{
		for(int iLine = 1; iLine <= 3; iLine++)
		{
			pPainter->DrawRect(pChosen->rShown.iX - iLine, pChosen->rShown.iY - iLine, pChosen->rShown.iWidth + 2 * iLine, pChosen->rShown.iHeight + 2 * iLine,
				COLOR_SELECT);
		}
	}
	const int iIcon = pChosen->Icon.Pixels() ? FORM_ICON_SIZE + 8 : 0;
	const int iMost = this->iWidth - 40 - iIcon;
	int iText = Painter::TextWidth(pChosen->sTitle);
	iText = (iText > iMost) ? iMost : iText;
	const int iLeft = (this->iWidth - iIcon - iText) / 2;
	if(iIcon)
	{
		pPainter->DrawImage(iLeft, this->iHeight - (TITLE_ROOM + FORM_ICON_SIZE) / 2, &pChosen->Icon);
	}
	pPainter->DrawTextFit(iLeft + iIcon, this->iHeight - (TITLE_ROOM + Painter::LineHeight()) / 2, pChosen->sTitle, COLOR_TASKBAR_TEXT, iMost);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_TASKBAR_LINE);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
