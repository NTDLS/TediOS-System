# CheckBox

`Forms/CheckBox.h`. A box with a text, that a click or Space checks and unchecks. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class CheckForm : public Form {
public:
	CheckForm(void)
	{
		this->SetText("CheckBox");
		this->SetClientSize(260, 90);

		this->Remember.SetText("Remember my name");
		this->Remember.SetLocation(16, 16);
		this->Remember.SetChecked(true);
		this->Remember.CheckedChanged.Add(this, &CheckForm::OnRemember);
		this->Add(&this->Remember);

		this->Name.SetBounds(16, 48, 228, 24);
		this->Add(&this->Name);
	}

private:
	void OnRemember(Component *pSender) { this->Name.SetEnabled(this->Remember.Checked()); }

	CheckBox Remember;
	TextBox Name;
};

extern "C" int ApplicationMain(void)
{
	CheckForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetChecked(bool bChecked)`<br>`bool Checked()` | Whether it is checked |
| `void SetText(const char *sText)`<br>`const char *Text()` | The text at the right of the box. A `&` is drawn as it is: it has no key with Alt |
| `void SetAutoSize(bool bAutoSize)` | `true`, the default: as wide as its text. `false`: it keeps its width |
| `static void DrawBox(Painter *pPainter, int iX, int iY, bool bChecked, bool bEnabled, bool bHot = false, bool bPressed = false)` | Only draws the box, `CHECKBOX_SIZE` (14) pixels wide and high. For a control of your own that has check boxes |
| `CheckedChanged` | Event: it was checked or unchecked, by the user or by `SetChecked()` |

A click anywhere on the control works, also on the text. `Click` is raised after `CheckedChanged`.

| Key | What it does |
|---|---|
| Space | Checks or unchecks it |

## From Control

`CheckBox` is a [Control](Control.md), so it also has these. The links say what they do.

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

22 pixels high, as wide as the text, a tab stop, not checked.

## Constants

Private, in `CheckBox.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `BOX_SIZE` | 14 | The width and height of the box |
| `TEXT_GAP` | 6 | Pixels between the box and the text |

There is no radio button. Use a [ComboBox](ComboBox.md) or a [ListBox](ListBox.md) to choose one of several things.
| `const char *TypeName()` | `"CheckBox"`, for the form [as text](../Forms/FormDescription.md) |
