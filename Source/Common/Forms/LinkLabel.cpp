////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LINKLABEL_CPP_
#define _FORMS_LINKLABEL_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    LinkLabel, see LinkLabel.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "LinkLabel.h"
#include "MessageBox.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

LinkLabel::LinkLabel(void)
{
	this->sAddress = NULL;
	this->SetTabStop(true);
}

LinkLabel::~LinkLabel(void)
{
	free(this->sAddress);
}

void LinkLabel::SetAddress(const char *sAddress)
{
	free(this->sAddress);
	this->sAddress = NULL;
	if(sAddress && sAddress[0])
	{
		this->sAddress = (char *)malloc(strlen(sAddress) + 1);
		if(this->sAddress)
		{
			strcpy(this->sAddress, sAddress);
		}
	}
}

const char *LinkLabel::Address(void)
{
	return this->sAddress ? this->sAddress : this->Text();
}

void LinkLabel::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const uint uColor = this->Enabled() ? COLOR_LINK : COLOR_GRAY_TEXT;
	const int iLine = Painter::LineHeight();
	const int iText = Painter::TextWidth(this->Text());
	const int iSpare = (iText < this->iWidth) ? this->iWidth - iText : 0;
	const int iLeft = (this->TextAlign() == TEXTALIGN_CENTER) ? iSpare / 2 : (this->TextAlign() == TEXTALIGN_RIGHT) ? iSpare : 0;
	pPainter->DrawTextAligned(Rect(0, 0, this->iWidth, iLine), this->Text(), uColor, this->TextAlign());
	pPainter->FillRect(iLeft, iLine - 2, this->iWidth - iSpare, 1, uColor);
	if(this->ShowsFocus())
	{
		pPainter->DrawFocusRect(0, 0, this->iWidth, this->iHeight, uColor);
	}
}

void LinkLabel::OnClick(void)
{
	Label::OnClick();
	const char *sAddress = this->Address();
	//Nothing but web addresses: the text of a link can come from anywhere. A quote would end the argument.
	if((strnicmp(sAddress, "http://", 7) != 0 && strnicmp(sAddress, "https://", 8) != 0 && strnicmp(sAddress, "www.", 4) != 0)
		|| IndexOf(sAddress, '"') >= 0)
	{
		return;
	}
	char sBrowser[APPLICATION_MAX_PATH];
	char sText[APPLICATION_MAX_PATH + 64];
	uint uId;
	snprintf(sText, sizeof(sText), "\"%s\"", sAddress);
	if(!FindInstalledApplication("Browser", sBrowser) || StartApplication(sBrowser, sText, &uId) != PROCESS_EXITED)
	{
		snprintf(sText, sizeof(sText), "The Browser could not be started for %s", sAddress);
		MessageBox::Show(NULL, sText, "Link", MB_OK, ICON_ERROR);
	}
}

bool LinkLabel::OnKeyDown(const KEYPRESS *pKey)
{
	if((pKey->uKey == KEY_SPACE || pKey->uKey == KEY_RETURN) && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)))
	{
		this->OnClick();
		return true;
	}
	return false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
