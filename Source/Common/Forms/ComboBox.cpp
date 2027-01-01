////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_COMBOBOX_CPP_
#define _FORMS_COMBOBOX_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ComboBox, see ComboBox.h. The open list is a form of its own, without a frame, above the other forms.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "ComboBox.h"
#include "FormDescription.h"
#include "ListBox.h"
#include "TextBox.h"
#include "Form.h"
#include "Application.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ARROW_WIDTH		20
#define REOPEN_TIME		250		//Milliseconds after the list closed in which a click does not open it again.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The text of an editable combo box.
class ComboEdit : public TextBox {
public:
	ComboEdit(ComboBox *pCombo) { this->pCombo = pCombo; }

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		if(pKey->uKey == KEY_F4 || (pKey->uKey == KEY_ARROWDOWN && (pKey->uModifiers & KEYMOD_ALT)))
		{
			this->pCombo->Open();
			return true;
		}
		if(!(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT | KEYMOD_SHIFT)) && (pKey->uKey == KEY_ARROWUP || pKey->uKey == KEY_ARROWDOWN))
		{
			this->pCombo->Step((pKey->uKey == KEY_ARROWUP) ? -1 : 1);
			return true;
		}
		return TextBox::OnKeyDown(pKey);
	}

	virtual void OnTextChanged(void)
	{
		TextBox::OnTextChanged();
		this->pCombo->Typed();
	}

private:
	ComboBox *pCombo;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ComboPopup : public Form {
public:
	ComboPopup(ComboBox *pCombo)
	{
		this->pCombo = pCombo;
		this->SetBorderStyle(FORMBORDER_NONE);
		this->SetShowInTaskbar(false);
		this->SetLayer(FORM_TOPMOST);
		this->SetMinimumSize(1, 1);
		this->List.SetBounds(0, 0, 100, 100);
		this->List.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->List.Click.Add(this, &ComboPopup::OnListClick);
		this->List.ItemActivated.Add(this, &ComboPopup::OnListClick);
		this->Add(&this->List);
		this->Deactivated.Add(this, &ComboPopup::OnDeactivated);
	}

	ListBox List;

protected:
	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		if(pKey->uKey == KEY_ESCAPE || pKey->uKey == KEY_F4 || (pKey->uKey == KEY_ARROWUP && (pKey->uModifiers & KEYMOD_ALT)))
		{
			this->pCombo->CloseList();
			return true;
		}
		if(pKey->uKey == KEY_TAB)
		{
			this->OnListClick(NULL); //Like Windows: Tab takes the item that is selected.
			return true;
		}
		return false;
	}

private:
	void OnListClick(Component *pSender)
	{
		const int iIndex = this->List.SelectedIndex();
		this->pCombo->CloseList();
		if(iIndex >= 0)
		{
			this->pCombo->Chosen(iIndex);
		}
	}

	void OnDeactivated(Component *pSender)
	{
		this->pCombo->CloseList();
	}

	ComboBox *pCombo;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ComboBox::ComboBox(void)
{
	this->iSelected = -1;
	this->uClosedAt = 0;
	this->pEdit = NULL;
	this->bEditable = false;
	this->iWidth = 160;
	this->iHeight = 24;
	this->SetTabStop(true);
	this->pPopup = new ComboPopup(this);
}

ComboBox::~ComboBox(void)
{
	this->CloseList();
	delete this->pPopup;
	delete this->pEdit;
}

ListBox *ComboBox::Items(void)
{
	return &this->pPopup->List;
}

int ComboBox::Add(const char *sText, void *pTag, uint uIcon)
{
	this->Invalidate();
	return this->Items()->Add(sText, pTag, uIcon);
}

void ComboBox::Remove(int iIndex)
{
	this->Items()->Remove(iIndex);
	if(iIndex == this->iSelected)
	{
		this->iSelected = -1;
		this->Invalidate();
		this->SelectedIndexChanged.Raise(this);
	}
	else if(iIndex < this->iSelected)
	{
		this->iSelected--;
	}
}

void ComboBox::Clear(void)
{
	this->Items()->Clear();
	this->SetSelectedIndex(-1);
	this->Invalidate();
}

int ComboBox::Count(void)
{
	return this->Items()->Count();
}

const char *ComboBox::ItemText(int iIndex)
{
	return this->Items()->ItemText(iIndex);
}

void *ComboBox::ItemTag(int iIndex)
{
	return this->Items()->ItemTag(iIndex);
}

int ComboBox::IndexOf(const char *sText)
{
	return this->Items()->IndexOf(sText);
}

void ComboBox::SetSelectedIndex(int iIndex)
{
	iIndex = (iIndex < -1 || iIndex >= this->Count()) ? -1 : iIndex;
	if(iIndex != this->iSelected)
	{
		this->iSelected = iIndex;
		this->Invalidate();
		if(this->bEditable && iIndex >= 0)
		{
			this->SetText(this->ItemText(iIndex));
		}
		this->SelectedIndexChanged.Raise(this);
	}
}

void ComboBox::Chosen(int iIndex)
{
	this->SetSelectedIndex(iIndex);
	if(this->bEditable)
	{
		this->SetText(this->ItemText(iIndex)); //Also the item that was chosen before, over what was typed.
		this->SelectAll();
	}
}

void ComboBox::Step(int iStep)
{
	int iNew = (this->iSelected < 0) ? 0 : this->iSelected + iStep;
	iNew = (iNew >= this->Count()) ? this->Count() - 1 : (iNew < 0) ? 0 : iNew;
	if(iNew >= 0)
	{
		this->Chosen(iNew);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ComboBox::SetEditable(bool bEditable)
{
	if(bEditable && !this->pEdit)
	{
		this->pEdit = new ComboEdit(this);
		this->pEdit->SetText(this->Text());
		this->Control::Add(this->pEdit); //Not an item.
	}
	this->bEditable = bEditable;
	if(this->pEdit)
	{
		this->pEdit->SetVisible(bEditable);
	}
	this->SetTabStop(!bEditable); //The box is the tab stop then.
	this->OnResize();
	this->Invalidate();
}

void ComboBox::SelectAll(void)
{
	if(this->bEditable)
	{
		this->pEdit->SelectAll();
	}
}

bool ComboBox::Focus(void)
{
	return this->bEditable ? this->pEdit->Focus() : Control::Focus();
}

void ComboBox::Typed(void)
{
	if(strcmp(this->pEdit->Text(), this->Text()))
	{
		this->iSelected = -1;
		this->SetText(this->pEdit->Text());
	}
}

void ComboBox::OnTextChanged(void)
{
	if(this->pEdit)
	{
		this->pEdit->SetText(this->Text()); //Nothing happens when it is the text already.
	}
	Control::OnTextChanged();
}

void ComboBox::OnResize(void)
{
	Control::OnResize();
	if(this->pEdit)
	{
		this->pEdit->SetBounds(0, 0, this->iWidth - ARROW_WIDTH, this->iHeight);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool ComboBox::IsOpen(void)
{
	return this->pPopup->IsOpen();
}

void ComboBox::Open(void)
{
	Form *pForm = this->FindForm();
	if(this->IsOpen() || !pForm || !pForm->IsOpen() || !this->Count())
	{
		return;
	}
	ListBox *pList = this->Items();
	const int iRows = (this->Count() < COMBOBOX_MAX_ROWS) ? this->Count() : COMBOBOX_MAX_ROWS;
	const int iHeight = iRows * pList->RowHeight() + 2;
	const int iLeft = pForm->Left() + this->FormX();
	int iTop = pForm->Top() + this->FormY() + this->iHeight;
	const Rect rWork = Application::WorkArea();
	if(iTop + iHeight > rWork.Bottom())
	{
		iTop = pForm->Top() + this->FormY() - iHeight; //Above it, where there is no room below.
	}
	this->pPopup->SetBounds(iLeft, iTop, this->iWidth, iHeight);
	pList->SetBounds(0, 0, this->iWidth, iHeight);
	pList->SetSelectedIndex(this->iSelected);
	ApplicationLoop::SetPopupOwner(pForm);
	if(!this->pPopup->Show())
	{
		ApplicationLoop::SetPopupOwner(NULL);
		return;
	}
	pList->Focus();
	this->Invalidate();
}

void ComboBox::CloseList(void)
{
	if(this->IsOpen())
	{
		this->pPopup->Close();
		this->uClosedAt = GetTickCount();
		ApplicationLoop::SetPopupOwner(NULL);
		this->Invalidate();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void ComboBox::OnDescribe(FormDescription *pOut)
{
	pOut->SetText(this->bEditable ? this->Text() : this->SelectedText());
	pOut->AddState("item %d of %d", this->iSelected + 1, this->Count());
}

void ComboBox::OnPaint(Painter *pPainter)
{
	const bool bEnabled = this->Enabled();
	const bool bHot = bEnabled && (this->IsMouseOver() || this->IsOpen());
	const bool bFocused = this->ShowsFocus() || this->IsOpen() || (this->bEditable && this->HasFocus());
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, bEnabled ? COLOR_CONTENT : COLOR_FACE);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, (bHot || bFocused) ? COLOR_SELECT : COLOR_BORDER);

	const int iArrowX = this->iWidth - ARROW_WIDTH;
	pPainter->FillRect(iArrowX, 1, ARROW_WIDTH - 1, this->iHeight - 2, bHot ? COLOR_BUTTON_HOT : COLOR_CONTENT);
	const uint uArrow = bEnabled ? COLOR_GLYPH : COLOR_GRAY_TEXT;
	const int iArrowY = this->iHeight / 2 - 2;
	for(int iLine = 0; iLine < 4; iLine++)
	{
		pPainter->FillRect(iArrowX + 6 + iLine, iArrowY + iLine, 8 - 2 * iLine, 1, uArrow);
	}

	if(this->bEditable)
	{
		return; //The box displays the text.
	}

	const Rect rText = Rect(3, 3, iArrowX - 5, this->iHeight - 6);
	uint uText = bEnabled ? this->ForeColor() : COLOR_GRAY_TEXT;
	if(this->ShowsFocus() && !this->IsOpen())
	{
		pPainter->FillRect(rText, COLOR_SELECT);
		uText = COLOR_SELECT_TEXT;
	}
	pPainter->DrawTextFit(rText.iX + 3, (this->iHeight - Painter::LineHeight()) / 2, this->SelectedText(), uText, rText.iWidth - 6);
}

void ComboBox::OnMouseDown(const MOUSEEVENT *pMouse)
{
	if(!(pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		return;
	}
	if(this->IsOpen())
	{
		this->CloseList();
	}
	else if(GetTickCount() - this->uClosedAt > REOPEN_TIME)
	{
		this->Open();
	}
}

void ComboBox::OnMouseEnter(void)
{
	this->Invalidate();
}

void ComboBox::OnMouseLeave(void)
{
	this->Invalidate();
}

bool ComboBox::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_F4 || (pKey->uKey == KEY_ARROWDOWN && (pKey->uModifiers & KEYMOD_ALT)))
	{
		this->Open();
		return true;
	}
	if(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT))
	{
		return false;
	}
	const int iLast = this->Count() - 1;
	switch(pKey->uKey)
	{
		case KEY_ARROWUP:
			this->SetSelectedIndex((this->iSelected > 0) ? this->iSelected - 1 : 0);
			return true;
		case KEY_ARROWDOWN:
			this->SetSelectedIndex((this->iSelected < iLast) ? this->iSelected + 1 : iLast);
			return true;
		case KEY_HOME:
			this->SetSelectedIndex(0);
			return true;
		case KEY_END:
			this->SetSelectedIndex(iLast);
			return true;
	}
	return false;
}

bool ComboBox::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	if(!(this->bEditable ? this->HasFocus() : this->Focused()) || !this->Count())
	{
		return false;
	}
	this->Step(pMouse->iWheel);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void ComboBox::ReservedComboBox1(void) {}
void ComboBox::ReservedComboBox2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
