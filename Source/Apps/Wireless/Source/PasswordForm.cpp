////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WIRELESS_PASSWORDFORM_CPP_
#define _WIRELESS_PASSWORDFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PasswordForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "PasswordForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PasswordForm::PasswordForm(const char *sName)
{
	this->bHidden = !sName[0];
	this->NameBox.SetText(sName);
	this->NameBox.SetReadOnly(!this->bHidden);
	this->PasswordBox.SetPasswordChar('*');
	if(this->bHidden)
	{
		this->PasswordLabel.SetText("Password, empty if it has none:");
		this->NameBox.Focus();
	}
	else{
		this->PasswordBox.Focus();
	}
}

PasswordForm::~PasswordForm(void)
{
	this->PasswordBox.SetText("");
}

void PasswordForm::OnDisplay(Component *pSender)
{
	this->PasswordBox.SetPasswordChar(this->DisplayBox.Checked() ? 0 : '*');
}

void PasswordForm::OnOk(Component *pSender)
{
	const bool bNone = this->bHidden && !this->Password()[0];
	const char *sWrong = !this->Name()[0] ? "Type the name of the network." : (!bNone && !Wifi::IsPassword(this->Password())) ? "A password has 8 to 63 characters." : NULL;
	if(sWrong)
	{
		MessageBox::Show(this, sWrong, this->Text(), MB_OK, ICON_WARNING);
		(this->Name()[0] ? &this->PasswordBox : &this->NameBox)->Focus();
		return;
	}
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
