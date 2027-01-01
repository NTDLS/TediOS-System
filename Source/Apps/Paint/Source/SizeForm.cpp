////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _PAINT_SIZEFORM_CPP_
#define _PAINT_SIZEFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SizeForm, see SizeForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "SizeForm.h"
#include "Drawing.h"
#include "Resources.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//0 if it is not a number from 1 to IMAGE_MAX_SIZE.
static int SizeOf(const char *sText)
{
	int iValue = 0;
	for(; *sText; sText++)
	{
		if(*sText < '0' || *sText > '9')
		{
			return 0;
		}
		iValue = iValue * 10 + (*sText - '0');
	}
	return (iValue <= IMAGE_MAX_SIZE) ? iValue : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//SizeForm:
SizeForm::SizeForm(void)
{
	char sText[48];
	this->iNewWidth = 0;
	this->iNewHeight = 0;
	snprintf(sText, sizeof(sText), "In pixels, 1 to %d.", IMAGE_MAX_SIZE);
	this->Hint.SetText(sText);
}

bool SizeForm::Ask(Form *pOwner, int *pWidth, int *pHeight)
{
	char sText[16];
	snprintf(sText, sizeof(sText), "%d", *pWidth);
	this->WidthText.SetText(sText);
	this->WidthText.SelectAll();
	snprintf(sText, sizeof(sText), "%d", *pHeight);
	this->HeightText.SetText(sText);
	this->HeightText.SelectAll();
	this->WidthText.Focus();
	if(this->ShowDialog(pOwner) != DIALOG_OK)
	{
		return false;
	}
	*pWidth = this->iNewWidth;
	*pHeight = this->iNewHeight;
	return true;
}

void SizeForm::OnOk(Component *pSender)
{
	this->iNewWidth = SizeOf(this->WidthText.Text());
	this->iNewHeight = SizeOf(this->HeightText.Text());
	if(!this->iNewWidth || !this->iNewHeight)
	{
		MessageBox::Show(this, this->Hint.Text(), this->Text(), MB_OK, ICON_WARNING);
		TextBox *pWrong = !this->iNewWidth ? &this->WidthText : &this->HeightText;
		pWrong->SelectAll();
		pWrong->Focus();
		return;
	}
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
