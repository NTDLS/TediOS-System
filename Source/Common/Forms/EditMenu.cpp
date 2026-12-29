////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_EDITMENU_CPP_
#define _FORMS_EDITMENU_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    See EditMenu.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "EditMenu.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

EditMenu::EditMenu(EditTarget *pTarget)
{
	this->pTarget = pTarget;
	this->pCut = this->Add("Cu&t", this, &EditMenu::OnCut);
	this->pCopy = this->Add("&Copy", this, &EditMenu::OnCopy);
	this->pPaste = this->Add("&Paste", this, &EditMenu::OnPaste);
	this->AddSeparator();
	this->Add("Select &all", this, &EditMenu::OnSelectAll);
	this->Opening.Add(this, &EditMenu::OnOpening);
}

void EditMenu::OnOpening(Component *pSender)
{
	this->pCut->SetEnabled(this->pTarget->CanCut());
	this->pCopy->SetEnabled(this->pTarget->CanCopy());
	this->pPaste->SetEnabled(this->pTarget->CanPaste());
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void EditMenu::ReservedEditMenu1(void) {}
void EditMenu::ReservedEditMenu2(void) {}
void EditTarget::ReservedEditTarget1(void) {}
void EditTarget::ReservedEditTarget2(void) {}
void EditTarget::ReservedEditTarget3(void) {}
void EditTarget::ReservedEditTarget4(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
