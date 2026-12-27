////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FORMDESCRIPTION_CPP_
#define _FORMS_FORMDESCRIPTION_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See FormDescription.h. It has each control draw itself once more, in memory that nobody sees, and writes down the texts.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../VAList.H"

#include "Form.h"
#include "FormDescription.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_DESCRIPTION		(512u * 1024)
#define MAX_DRAWN_TEXTS		8192u			//Of one control.
#define MAX_DRAWN_BYTES		(128u * 1024)
#define SHADOW_DISTANCE		2
#define MAX_CONTROL_TEXT	8192u			//More of a text is cut off.
#define MAX_SHOWN_LEVELS	32u

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FormDescription::FormDescription(void)
{
	this->pOut = (char *)malloc(MAX_DESCRIPTION);
	this->uOut = 0;
	this->sControlText = NULL;
	this->sState[0] = '\0';
	this->pTexts = (DRAWNTEXT *)malloc(MAX_DRAWN_TEXTS * sizeof(DRAWNTEXT));
	this->uTexts = 0;
	this->pText = (char *)malloc(MAX_DRAWN_BYTES);
	this->uText = 0;
}

FormDescription::~FormDescription(void)
{
	free(this->pOut);
	free(this->pTexts);
	free(this->pText);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FormDescription::Add(const char *pText, uint uLength)
{
	const uint uRest = MAX_DESCRIPTION - this->uOut;
	uLength = (uLength < uRest) ? uLength : uRest;
	memcpy(this->pOut + this->uOut, pText, uLength);
	this->uOut += uLength;
}

void FormDescription::AddQuoted(const char *pText, uint uLength)
{
	const bool bCut = uLength > MAX_CONTROL_TEXT;
	uLength = bCut ? MAX_CONTROL_TEXT : uLength;
	this->Add(" \"", 2);
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		const char c = pText[uChar];
		switch(c)
		{
			case '\n': this->Add("\\n", 2); break;
			case '\t': this->Add("\\t", 2); break;
			case '\r': break;
			case '"': this->Add("\\\"", 2); break;
			case '\\': this->Add("\\\\", 2); break;
			default: this->Add(&c, 1); break;
		}
	}
	this->Add(bCut ? "\"..." : "\"", bCut ? 4 : 1);
}

void FormDescription::AddLine(uint uLevel, const char *sWhat, const Rect &rArea)
{
	char sLine[128];
	for(uint uTab = 0; uTab < uLevel && uTab < MAX_SHOWN_LEVELS; uTab++)
	{
		this->Add("\t", 1);
	}
	snprintf(sLine, sizeof(sLine), "%s %d,%d %dx%d", sWhat, rArea.iX, rArea.iY, rArea.iWidth, rArea.iHeight);
	this->Add(sLine, strlen(sLine));
}

void FormDescription::AddState(const char *sFormat, ...)
{
	const uint uLength = strlen(this->sState);
	if(uLength + 2 >= sizeof(this->sState))
	{
		return;
	}
	this->sState[uLength] = ' ';
	va_list args;
	va_start(args, sFormat);
	vsnprintf(this->sState + uLength + 1, sizeof(this->sState) - uLength - 1, sFormat, args);
	va_end(args);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Pieces of one line that follow each other are one text: a control can draw each word, or each letter, on its own.
void FormDescription::OnText(const Rect &rText, const Rect &rClip, const char *sText, uint uLength)
{
	if(!rText.Intersect(rClip).IsEmpty())
	{
		this->AddDrawn(rText, sText, uLength, true);
	}
}

void FormDescription::AddPart(const Rect &rArea, const char *sText)
{
	const Rect rPart = rArea.Offset(this->rControl.iX, this->rControl.iY);
	if(sText && !rPart.Intersect(this->rSeen).IsEmpty())
	{
		this->AddDrawn(rPart, sText, strlen(sText), false);
	}
}

void FormDescription::AddDrawn(const Rect &rText, const char *sText, uint uLength, bool bMerge)
{
	if(!uLength || this->uText + uLength > MAX_DRAWN_BYTES)
	{
		return;
	}
	DRAWNTEXT *pLast = this->uTexts ? &this->pTexts[this->uTexts - 1] : NULL;
	const bool bMore = bMerge && pLast && pLast->rArea.iY == rText.iY && pLast->rArea.iHeight == rText.iHeight && pLast->rArea.Right() == rText.iX;
	if(!bMore && this->uTexts == MAX_DRAWN_TEXTS)
	{
		return;
	}
	memcpy(this->pText + this->uText, sText, uLength);
	if(bMore)
	{
		pLast->rArea.iWidth += rText.iWidth;
		pLast->uLength += uLength;
	}
	else{
		DRAWNTEXT *pNew = &this->pTexts[this->uTexts++];
		pNew->rArea = rText;
		pNew->uStart = this->uText;
		pNew->uLength = uLength;
	}
	this->uText += uLength;
}

//The same text is drawn again right after it, a pixel or two beside it.
bool FormDescription::IsShadow(uint uDrawn) const
{
	if(uDrawn + 1 >= this->uTexts)
	{
		return false;
	}
	const DRAWNTEXT &This = this->pTexts[uDrawn];
	const DRAWNTEXT &Next = this->pTexts[uDrawn + 1];
	const int iX = Next.rArea.iX - This.rArea.iX;
	const int iY = Next.rArea.iY - This.rArea.iY;
	return iX >= -SHADOW_DISTANCE && iX <= SHADOW_DISTANCE && iY >= -SHADOW_DISTANCE && iY <= SHADOW_DISTANCE && This.uLength == Next.uLength
		&& memcmp(this->pText + This.uStart, this->pText + Next.uStart, This.uLength) == 0;
}

//Is this drawn text the text of the control? That can have an "&" for the letter that is underlined.
static bool IsSameText(const char *sControl, const char *pDrawn, uint uLength)
{
	uint uDrawn = 0;
	for(; *sControl; sControl++)
	{
		if(*sControl == '&' && sControl[1] && (uDrawn == uLength || pDrawn[uDrawn] != '&' || sControl[1] == '&'))
		{
			sControl++;
		}
		if(uDrawn == uLength || pDrawn[uDrawn++] != *sControl)
		{
			return false;
		}
	}
	return uDrawn == uLength;
}

static bool IsBlank(const char *pText, uint uLength)
{
	while(uLength && (pText[uLength - 1] == ' ' || pText[uLength - 1] == '\t'))
	{
		uLength--;
	}
	return uLength == 0;
}

void FormDescription::AddControl(Control *pControl, Painter *pPainter, const Rect &rClip, uint uLevel)
{
	const Rect rArea(pControl->FormX(), pControl->FormY(), pControl->Width(), pControl->Height());
	const Rect rSeen = rArea.Intersect(rClip);
	if(rSeen.IsEmpty())
	{
		return;
	}
	this->rControl = rArea;
	this->rSeen = rSeen;
	this->uTexts = 0;
	this->uText = 0;
	this->sControlText = NULL;
	this->sState[0] = '\0';
	if(!pControl->Enabled())
	{
		this->AddState("disabled");
	}
	if(pControl->Focused())
	{
		this->AddState("focused");
	}
	pControl->OnDescribe(this);
	this->AddLine(uLevel, pControl->TypeName(), rArea);
	this->Add(this->sState, strlen(this->sState));
	const char *sText = this->sControlText ? this->sControlText : "";
	if(*sText)
	{
		this->AddQuoted(sText, strlen(sText));
	}
	this->Add("\n", 1);

	pPainter->SetOrigin(rArea.iX, rArea.iY);
	pPainter->SetClip(rSeen);
	pControl->OnPaint(pPainter);
	for(uint uDrawn = 0; uDrawn < this->uTexts; uDrawn++)
	{
		const DRAWNTEXT *pDrawn = &this->pTexts[uDrawn];
		if(!this->IsShadow(uDrawn) && !IsBlank(this->pText + pDrawn->uStart, pDrawn->uLength) && !(*sText && IsSameText(sText, this->pText + pDrawn->uStart, pDrawn->uLength)))
		{
			this->AddLine(uLevel + 1, "text", pDrawn->rArea);
			this->AddQuoted(this->pText + pDrawn->uStart, pDrawn->uLength);
			this->Add("\n", 1);
		}
	}
	const Rect rClient = pControl->ClientRect().Offset(rArea.iX, rArea.iY).Intersect(rSeen);
	for(Control *pChild = pControl->pFirstChild; pChild; pChild = pChild->pNext)
	{
		if(pChild->bVisible)
		{
			this->AddControl(pChild, pPainter, rClient, uLevel + 1);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FormDescription::Answer(Form *pForm, uint uId)
{
	FormDescription *pDescription = new FormDescription();
	uint *pPixels = (uint *)calloc(pForm->Width() * pForm->Height(), sizeof(uint));
	if(pPixels && pDescription->pOut && pDescription->pTexts && pDescription->pText)
	{
		Painter Paint(pPixels, pForm->Width(), pForm->Height());
		Paint.SetRecorder(pDescription);
		pDescription->AddControl(pForm, &Paint, Rect(0, 0, pForm->Width(), pForm->Height()), 0);
		(void)Desktop::AnswerDescribe(uId, pDescription->pOut, pDescription->uOut);
	}
	free(pPixels);
	delete pDescription;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
