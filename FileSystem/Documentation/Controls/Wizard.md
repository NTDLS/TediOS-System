# Wizard

`Forms/Wizard.h`. Pages that are gone through one after the other, like in a setup. It draws a bar at the top with a picture, the title and the
description of the page, a line under it, and a line above its own buttons: *Back*, *Next* and *Cancel*. A page is any control, normally a
[Panel](Panel.md) with the controls of that step. Only the current one is visible. Everything of [Control](Control.md) works on it. Since 1.4.

## Example

```cpp
#include "Common/Forms/Forms.h"

class NameWizard : public Form {
public:
	NameWizard(void)
	{
		this->SetText("Your name");
		this->SetClientSize(480, 320);

		this->NameLabel.SetText("Name:");
		this->NameLabel.SetLocation(16, 16);				//In the page, not in the form.
		this->Name.SetBounds(80, 12, 240, 24);
		this->NamePage.Add(&this->NameLabel);
		this->NamePage.Add(&this->Name);

		this->Done.SetText("Click Finish to close.");
		this->Done.SetLocation(16, 16);
		this->DonePage.Add(&this->Done);

		this->Steps.SetBounds(0, 0, this->ClientWidth(), this->ClientHeight());
		this->Steps.AddPage(&this->NamePage, "Your name", "Who is this for?", "&Next");
		this->Steps.AddPage(&this->DonePage, "Done", "Everything is set.", "&Finish");
		this->Steps.NextClicked.Add(this, &NameWizard::OnNext);
		this->Steps.CancelClicked.Add(this, &NameWizard::OnCancel);
		this->Add(&this->Steps);
		this->SetAcceptButton(this->Steps.NextButton());
		this->SetCancelButton(this->Steps.CancelButton());
	}

private:
	void OnNext(Component *pSender)
	{
		if(this->Steps.CurrentPage() + 1 == this->Steps.PageCount())
		{
			this->Close();
		}
		else{
			this->Steps.ShowNext();
		}
	}
	void OnCancel(Component *pSender) { this->Close(); }

	Wizard Steps;
	Panel NamePage;
	Panel DonePage;
	Label NameLabel;
	TextBox Name;
	Label Done;
};

extern "C" int ApplicationMain(void)
{
	NameWizard Main;
	return Application::Run(&Main);
}
```

The [setup](../Libraries/Setup.md#the-setup) is made with it, see `Source\Apps\SetupStub`, whose pages are panels of a
[form file](../Forms/Design.md).

## Members

| Member | What it does |
|---|---|
| `bool AddPage(Control *pPage, const char *sTitle, const char *sDescription, const char *sNext = "&Next")` | Moves the page into the wizard, where it fills the room between the lines. `sNext` is the text of *Next* on it. The first page is displayed. False with `WIZARD_MAX_PAGES` pages already, or without memory |
| `void ShowPage(uint uPage)` | Displays that page, from 0, and gives *Next* the focus |
| `void ShowNext()` | The page after this one, if there is one |
| `uint CurrentPage()` | The one that is displayed, from 0 |
| `uint PageCount()` | How many there are |
| `void SetImage(const Image *pImage)` | At the left of the bar, at its size, which can be up to 64 pixels high. Not owned: it has to stay. `NULL` for none |
| `void SetCanGoBack(bool bCan)` | `true`, the default: *Back* is displayed after the first page |
| `void SetCanCancel(bool bCan)` | `true`, the default: *Cancel* is displayed |
| `Button *NextButton()` | For `Form::SetAcceptButton()` |
| `Button *CancelButton()` | For `Form::SetCancelButton()` |

*Back* goes to the page before by itself. *Next* only raises `NextClicked`: the form decides, and calls `ShowNext()` to go on. Call
`NextButton()->Focus()` after adding the wizard to the form, if Enter has to go on from the first page even when it has something that takes the
focus, like a link.

| Constant | Value | What it is |
|---|---|---|
| `WIZARD_MAX_PAGES` | 16 | The most pages |
| `WIZARD_HEADER_HEIGHT` | 64 | The bar at the top, without its line |
| `WIZARD_FOOTER_HEIGHT` | 48 | The line at the bottom and the buttons |

A page is as wide as the wizard, and its height less `WIZARD_HEADER_HEIGHT + 1 + WIZARD_FOOTER_HEIGHT`.

## Events

| Event | When |
|---|---|
| `NextClicked` | *Next* was clicked |
| `CancelClicked` | *Cancel* was clicked |
| `PageChanged` | Another page is displayed |

## From Control

`Wizard` is a [Control](Control.md), so it also has these. The links say what they do.

| For | Members |
|---|---|
| [Position and size](Control.md#position-and-size) | `SetBounds(iX, iY, iWidth, iHeight)`, `Bounds()`, `SetLocation(iX, iY)`, `Left()`, `Top()`, `SetSize(iWidth, iHeight)`, `Width()`, `Height()`, `SetAnchor(uAnchor)`, `Anchor()`, `ClientRect()`, `ClientWidth()`, `ClientHeight()`, `FormX()`, `FormY()` |
| [Displayed and enabled](Control.md#state) | `SetVisible(bVisible)`, `Visible()`, `IsShown()`, `SetEnabled(bEnabled)`, `Enabled()` |
| [Colors](Control.md#state) | `SetBackColor(uColor)`, `BackColor()`, `SetForeColor(uColor)`, `ForeColor()` |
| [Anything of the application](Control.md#state) | `SetTag(pTag)`, `Tag()` |
| [Parent and children](Control.md#parent-and-children) | `Add(pChild)`, `Remove(pChild)`, `Parent()`, `FindForm()` |
| [Drawing it again](Control.md#drawing) | `Invalidate()`, `Invalidate(rArea)` |
| [Events](Control.md#events) | `Click`, `DoubleClick`, `TextChanged`, `Resize`, `GotFocus`, `LostFocus`, `ItemDrag`, `DragOver`, `DragLeave`, `DragDrop` |

## Defaults

No pages, no picture, *Back* and *Cancel* allowed, anchored to all four sides, not a tab stop. `const char *TypeName()` is `"Wizard"`, for the
form [as text](../Forms/FormDescription.md).
