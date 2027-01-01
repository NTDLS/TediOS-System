////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_WIZARD_CPP_
#define _FORMS_WIZARD_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Wizard, see Wizard.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "Wizard.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define WIZARD_MARGIN		16	//From the edges to the picture and the buttons.
#define WIZARD_BUTTON_GAP	8	//Between Next and Cancel.
#define WIZARD_INDENT		12	//Of the description, under the title.

//A copy of the text for the wizard to keep, NULL without memory.
static char *CopyOf(const char *sText)
{
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	if(sCopy)
	{
		strcpy(sCopy, sText);
	}
	return sCopy;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

Wizard::Wizard(void)
{
	this->uPages = 0;
	this->uPage = 0;
	this->pImage = NULL;
	this->bCanGoBack = true;
	this->bCanCancel = true;
	this->Back.SetText("&Back");
	this->Next.SetText("&Next");
	this->Cancel.SetText("Cancel");
	this->Back.Click.Add(this, &Wizard::OnBack);
	this->Next.Click.Add(this, &Wizard::OnNext);
	this->Cancel.Click.Add(this, &Wizard::OnCancel);
	this->Add(&this->Back);
	this->Add(&this->Next);
	this->Add(&this->Cancel);
	this->SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
}

Wizard::~Wizard(void)
{
	for(uint uPage = 0; uPage < this->uPages; uPage++)
	{
		free(this->Pages[uPage].sTitle);
		free(this->Pages[uPage].sDescription);
		free(this->Pages[uPage].sNext);
	}
}

bool Wizard::AddPage(Control *pPage, const char *sTitle, const char *sDescription, const char *sNext)
{
	if(this->uPages == WIZARD_MAX_PAGES)
	{
		return false;
	}
	PAGE *pNew = &this->Pages[this->uPages];
	pNew->pControl = pPage;
	pNew->sTitle = CopyOf(sTitle);
	pNew->sDescription = CopyOf(sDescription);
	pNew->sNext = CopyOf(sNext);
	if(!pNew->sTitle || !pNew->sDescription || !pNew->sNext)
	{
		free(pNew->sTitle);
		free(pNew->sDescription);
		free(pNew->sNext);
		return false;
	}
	this->uPages++;

	if(pPage->Parent())
	{
		pPage->Parent()->Remove(pPage);
	}
	this->Add(pPage);
	//The buttons come after the pages, so that Tab goes through the page first.
	Button *pButtons[] = { &this->Back, &this->Next, &this->Cancel };
	for(uint uButton = 0; uButton < 3; uButton++)
	{
		this->Remove(pButtons[uButton]);
		this->Add(pButtons[uButton]);
	}
	this->Arrange();
	return true;
}

void Wizard::ShowPage(uint uPage)
{
	if(uPage >= this->uPages || uPage == this->uPage)
	{
		return;
	}
	this->uPage = uPage;
	this->Arrange();
	//Enter goes on, also when the focus was on a page that is gone.
	(void)this->Next.Focus();
	this->PageChanged.Raise(this);
}

void Wizard::ShowNext(void)
{
	this->ShowPage(this->uPage + 1);
}

void Wizard::SetImage(const Image *pImage)
{
	this->pImage = pImage;
	this->Invalidate();
}

void Wizard::SetCanGoBack(bool bCan)
{
	this->bCanGoBack = bCan;
	this->Arrange();
}

void Wizard::SetCanCancel(bool bCan)
{
	this->bCanCancel = bCan;
	this->Arrange();
}

//Next is at the right edge when there is no Cancel, and Back is always at the left of Next.
void Wizard::Arrange(void)
{
	const int iTop = WIZARD_HEADER_HEIGHT + 1;
	for(uint uPage = 0; uPage < this->uPages; uPage++)
	{
		this->Pages[uPage].pControl->SetBounds(0, iTop, this->iWidth, this->iHeight - iTop - WIZARD_FOOTER_HEIGHT);
		this->Pages[uPage].pControl->SetVisible(uPage == this->uPage);
	}
	if(this->uPages)
	{
		this->Next.SetText(this->Pages[this->uPage].sNext);
	}
	const int iButtonTop = this->iHeight - WIZARD_FOOTER_HEIGHT + (WIZARD_FOOTER_HEIGHT - this->Next.Height()) / 2;
	int iRight = this->iWidth - WIZARD_MARGIN;
	if(this->bCanCancel)
	{
		iRight -= this->Cancel.Width();
		this->Cancel.SetLocation(iRight, iButtonTop);
		iRight -= WIZARD_BUTTON_GAP;
	}
	iRight -= this->Next.Width();
	this->Next.SetLocation(iRight, iButtonTop);
	this->Back.SetLocation(iRight - this->Back.Width(), iButtonTop);
	this->Cancel.SetVisible(this->bCanCancel);
	this->Back.SetVisible(this->bCanGoBack && this->uPage > 0);
	this->Invalidate();
}

void Wizard::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	pPainter->FillRect(0, 0, this->iWidth, WIZARD_HEADER_HEIGHT, COLOR_CONTENT);
	pPainter->FillRect(0, WIZARD_HEADER_HEIGHT, this->iWidth, 1, COLOR_LINE);
	pPainter->FillRect(0, this->iHeight - WIZARD_FOOTER_HEIGHT, this->iWidth, 1, COLOR_LINE);

	int iLeft = WIZARD_MARGIN;
	if(this->pImage)
	{
		pPainter->DrawImage(iLeft, (WIZARD_HEADER_HEIGHT - this->pImage->Height()) / 2, this->pImage);
		iLeft += this->pImage->Width() + WIZARD_INDENT;
	}
	if(!this->uPages)
	{
		return;
	}
	const PAGE *pPage = &this->Pages[this->uPage];
	const int iLine = Painter::LineHeight();
	const int iTitleTop = (WIZARD_HEADER_HEIGHT - 2 * iLine - 4) / 2;
	const int iRoom = this->iWidth - iLeft - WIZARD_MARGIN;
	//There is no bold font: drawn twice, a pixel apart.
	pPainter->DrawTextFit(iLeft, iTitleTop, pPage->sTitle, COLOR_TEXT, iRoom);
	pPainter->DrawTextFit(iLeft + 1, iTitleTop, pPage->sTitle, COLOR_TEXT, iRoom);
	pPainter->DrawTextFit(iLeft + WIZARD_INDENT, iTitleTop + iLine + 4, pPage->sDescription, COLOR_TEXT, iRoom - WIZARD_INDENT);
}

void Wizard::OnResize(void)
{
	this->Arrange();
	Control::OnResize();
}

void Wizard::OnBack(Component *pSender)
{
	if(this->uPage > 0)
	{
		this->ShowPage(this->uPage - 1);
	}
}

void Wizard::OnNext(Component *pSender)
{
	this->NextClicked.Raise(this);
}

void Wizard::OnCancel(Component *pSender)
{
	this->CancelClicked.Raise(this);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void Wizard::ReservedWizard1(void) {}
void Wizard::ReservedWizard2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
