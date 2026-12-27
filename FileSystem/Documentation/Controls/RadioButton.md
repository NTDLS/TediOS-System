# RadioButton

`Forms/RadioButton.h`. A circle with a text. Of all that are on the same parent only one is checked: a click on another one unchecks it. Everything of [Control](Control.md)
works on it.

A second group needs a parent of its own, like a [Panel](Panel.md) with `PANELBORDER_GROUP`, which has a border and a title.

## Example

```cpp
#include "Common/Forms/Forms.h"

class SizeForm : public Form {
public:
	SizeForm(void)
	{
		this->SetText("RadioButton");
		this->SetClientSize(260, 130);

		this->Sizes.SetText("Size");
		this->Sizes.SetBorderStyle(PANELBORDER_GROUP);
		this->Sizes.SetBounds(16, 12, 228, 78);
		this->Add(&this->Sizes);

		this->Small.SetText("Small");
		this->Small.SetLocation(12, 22);
		this->Small.SetChecked(true);
		this->Small.CheckedChanged.Add(this, &SizeForm::OnSize);
		this->Sizes.Add(&this->Small);

		this->Large.SetText("Large");
		this->Large.SetLocation(12, 46);
		this->Sizes.Add(&this->Large);

		this->Chosen.SetLocation(16, 100);
		this->Chosen.SetText("Small");
		this->Add(&this->Chosen);
	}

private:
	void OnSize(Component *pSender) { this->Chosen.SetText(this->Small.Checked() ? "Small" : "Large"); }

	Panel Sizes;
	RadioButton Small;
	RadioButton Large;
	Label Chosen;
};

extern "C" int ApplicationMain(void)
{
	SizeForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetChecked(bool bChecked)`<br>`bool Checked()` | Whether it is checked. `true` unchecks the others of its group. Without a call of it none is checked at first |
| `RadioButton *CheckedOne()` | The one of its group that is checked, `NULL` if there is none |
| `void SetText(const char *sText)`<br>`const char *Text()` | The text at the right of the circle. A `&` is drawn as it is: it has no key with Alt |
| `void SetAutoSize(bool bAutoSize)` | `true`, the default: as wide as its text. `false`: it keeps its width |
| `static void DrawCircle(Painter *pPainter, int iX, int iY, bool bChecked, bool bEnabled, bool bHot = false, bool bPressed = false)` | Only draws the circle, `RADIOBUTTON_SIZE` (15) pixels wide and high. For a control of your own that has them |
| `CheckedChanged` | Event: it was checked or unchecked, by the user or by the code. The one that was checked before raises it too |

A click anywhere on the control works, also on the text.

| Key | What it does |
|---|---|
| Space | Checks it |
| Down, Right, Up, Left | Checks the next or previous one of the group, by their places, and goes to it |

## From Control

`RadioButton` is a [Control](Control.md), so it also has these. The links say what they do.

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
| `const char *TypeName()` | `"RadioButton"`, for the form [as text](../Forms/FormDescription.md) |

## Defaults

22 pixels high, as wide as the text, a tab stop, not checked.
