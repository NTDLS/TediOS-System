# Button

`Forms/Button.h`. Raises `Click` when it is clicked. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/sprintf.H"

class ButtonForm : public Form {
public:
	ButtonForm(void)
	{
		this->iCount = 0;
		this->SetText("Button");
		this->SetClientSize(240, 100);

		this->Result.SetText("Not clicked yet");
		this->Result.SetLocation(16, 16);
		this->Add(&this->Result);

		this->Count.SetText("&Count");
		this->Count.SetLocation(16, 50);
		this->Count.Click.Add(this, &ButtonForm::OnCount);
		this->Add(&this->Count);

		this->Done.SetText("Close");
		this->Done.SetLocation(120, 50);
		this->Done.SetDialogResult(DIALOG_OK);		//A click closes the form.
		this->Add(&this->Done);

		this->SetAcceptButton(&this->Count);		//Enter.
		this->SetCancelButton(&this->Done);			//Escape.
	}

private:
	void OnCount(Component *pSender)
	{
		char sText[64];
		snprintf(sText, sizeof(sText), "Clicked %d times", ++this->iCount);
		this->Result.SetText(sText);
	}

	Label Result;
	Button Count;
	Button Done;
	int iCount;
};

extern "C" int ApplicationMain(void)
{
	ButtonForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetText(const char *sText)`<br>`const char *Text()` | The text, in the middle. A `&` underlines the next letter, and Alt with that letter clicks the button. `&&` is one `&` |
| `void SetImage(const Image *pImage)` | A picture at the left of the text, both in the middle. The button does not own it: it has to stay, like that of a [resource](../Guide/Resources.md). `NULL` for none |
| `int ContentWidth()` | Of the picture and the text, to make the button wide enough |
| `void SetDialogResult(int iResult)` | A click also closes the form, after the handlers of `Click`, and `Form::ShowDialog()` returns this. `DIALOG_NONE`, the default, leaves the form open |
| `int DialogResult()` | What was set |
| `Click` | Event of [Control](Control.md#events) |

The results are `DIALOG_NONE`, `DIALOG_OK`, `DIALOG_CANCEL`, `DIALOG_YES` and `DIALOG_NO`, see [Dialogs](../Forms/Dialogs.md).

## Keys

| Key | What it does |
|---|---|
| Space, Enter | Clicks it, while it has the focus |
| Alt + the `&` letter | Clicks it from anywhere on the form |
| Enter, Escape | Clicks the `AcceptButton` or `CancelButton` of the form from anywhere, unless another control uses the key |

## From Control

`Button` is a [Control](Control.md), so it also has these. The links say what they do.

| For | Members |
|---|---|
| [Text](Control.md#state) | `SetText(sText)`, `Text()` |
| [Position and size](Control.md#position-and-size) | `SetBounds(iX, iY, iWidth, iHeight)`, `Bounds()`, `SetLocation(iX, iY)`, `Left()`, `Top()`, `SetSize(iWidth, iHeight)`, `Width()`, `Height()`, `SetAnchor(uAnchor)`, `Anchor()`, `ClientRect()`, `ClientWidth()`, `ClientHeight()`, `FormX()`, `FormY()` |
| [Displayed and enabled](Control.md#state) | `SetVisible(bVisible)`, `Visible()`, `IsShown()`, `SetEnabled(bEnabled)`, `Enabled()` |
| [Colors](Control.md#state) | `SetBackColor(uColor)`, `BackColor()`, `SetForeColor(uColor)`, `ForeColor()` |
| [Anything of the application](Control.md#state) | `SetTag(pTag)`, `Tag()` |
| [Focus](Control.md#focus-and-input) | `SetTabStop(bTabStop)`, `TabStop()`, `CanFocus()`, `Focus()`, `Focused()` |
| [Clicks and the mouse](Control.md#focus-and-input) | `PerformClick()`, `SetContextMenu(pMenu)`, `GetContextMenu()`, `SetMouseThrough(bThrough)`, `MouseThrough()` |
| [Drag and drop](Control.md#focus-and-input) | `SetAllowDrop(bAllow)`, `AllowDrop()`, `SetAllowDropFiles(bAllow)`, `AllowDropFiles()` |
| [Parent and children](Control.md#parent-and-children) | `Add(pChild)`, `Remove(pChild)`, `Parent()`, `FindForm()` |
| [Drawing it again](Control.md#drawing) | `Invalidate()`, `Invalidate(rArea)` |
| [Events](Control.md#events) | `Click`, `DoubleClick`, `TextChanged`, `Resize`, `GotFocus`, `LostFocus`, `ItemDrag`, `DragOver`, `DragLeave`, `DragDrop` |

## Defaults

88 x 26 pixels, and a tab stop. `Button` is the only control whose `&` works with Alt. A `CheckBox` or `Label` displays a `&` as it is.

## Colors

`COLOR_BUTTON`, `COLOR_BUTTON_BORDER`, `COLOR_BUTTON_HOT` (the mouse is over it) and `COLOR_BUTTON_PRESSED`, from
the [theme](../Guide/Themes.md). `SetBackColor()` does not change them.
| `const char *TypeName()` | `"Button"`, for the form [as text](../Forms/FormDescription.md) |
