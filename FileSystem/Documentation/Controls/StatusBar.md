# StatusBar

`Forms/StatusBar.h`. A line at the bottom of a form, see [Form::SetStatusBar()](../Forms/Form.md#menu-bar-and-status-bar). Its text is at
the left, and panels of a fixed width are at the right. Everything of [Control](Control.md) works on it.

In a `FORMBORDER_SIZABLE` form, a status bar in the bottom right corner has a size grip: dragging it resizes the form. It is not there while the form is maximized.
Only the grip of the one of `Form::SetStatusBar()` resizes.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/sprintf.H"

class StatusForm : public Form {
public:
	StatusForm(void)
	{
		this->SetText("StatusBar");
		this->SetClientSize(400, 200);

		this->Status.SetText("Ready");
		this->iLinePanel = this->Status.AddPanel(90);
		this->iModePanel = this->Status.AddPanel(60);
		this->Status.SetPanelText(this->iModePanel, "INS");
		this->SetStatusBar(&this->Status);				//Adds it and places it.

		const Rect rContent = this->ContentRect();		//What is left for the rest.
		this->Text.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
		this->Text.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Text.CursorMoved.Add(this, &StatusForm::OnCursor);
		this->Add(&this->Text);
		this->OnCursor(NULL);
	}

private:
	void OnCursor(Component *pSender)
	{
		char sText[32];
		snprintf(sText, sizeof(sText), "Line %d", this->Text.CursorPosition().iLine + 1);
		this->Status.SetPanelText(this->iLinePanel, sText);
	}

	TextEditor Text;
	StatusBar Status;
	int iLinePanel;
	int iModePanel;
};

extern "C" int ApplicationMain(void)
{
	StatusForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetText(const char *sText)`<br>`const char *Text()` | The text at the left. It ends with `...` when it does not fit |
| `int AddPanel(int iWidth)` | Adds a panel at the right and returns its index. The last one added is the one most to the right. -1 if there are `STATUSBAR_MAX_PANELS` already |
| `void SetPanelWidth(int iPanel, int iWidth)` | Makes a panel that is there wider or narrower, like after the form was resized |
| `void SetPanelText(int iPanel, const char *sText)`<br>`const char *PanelText(int iPanel)` | The text of a panel |
| `Rect PanelArea(int iPanel)` | Where it is, in the bar. Empty if there is no such panel |

## From Control

`StatusBar` is a [Control](Control.md), so it also has these. The links say what they do.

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

22 pixels high, `COLOR_FACE`. The form does not own it: make it a member of the form.

## Constants

| Constant | Value | Meaning |
|---|---|---|
| `STATUSBAR_HEIGHT` | 22 | Its height |
| `GRIP_SIZE` | 16 | Private, in `StatusBar.cpp` and `Form.cpp`: pixels of the square of the size grip, in each direction |
| `STATUSBAR_MAX_PANELS` | 6 | The most panels in one status bar |
| `const char *TypeName()` | `"StatusBar"`, for the form [as text](../Forms/FormDescription.md) |
