# Label

`Forms/Label.h`. Text that the user can not change. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class LabelForm : public Form {
public:
	LabelForm(void)
	{
		this->SetText("Label");
		this->SetClientSize(300, 120);

		this->Title.SetText("Two lines\nin one label");		//As large as its text.
		this->Title.SetLocation(16, 12);
		this->Add(&this->Title);

		this->Price.SetAutoSize(false);						//A fixed size, to align the text in it.
		this->Price.SetBounds(16, 60, 268, 20);
		this->Price.SetTextAlign(TEXTALIGN_RIGHT);
		this->Price.SetForeColor(COLOR_ERROR);
		this->Price.SetText("12.50");
		this->Add(&this->Price);
	}

private:
	Label Title;
	Label Price;
};

extern "C" int ApplicationMain(void)
{
	LabelForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetText(const char *sText)`<br>`const char *Text()` | The text. `\n` starts a new line. Long lines are not wrapped |
| `void SetAutoSize(bool bAutoSize)`<br>`bool AutoSize()` | `true`, the default: the label is as large as its text. `false`: it keeps its size, and what does not fit is cut off |
| `void SetTextAlign(uint uAlign)`<br>`uint TextAlign()` | Where each line is: `TEXTALIGN_LEFT` (the default), `TEXTALIGN_CENTER` or `TEXTALIGN_RIGHT`. Only useful without `AutoSize` |

## From Control

`Label` is a [Control](Control.md), so it also has these. The links say what they do.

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

As large as the text in the [font of all forms](../API/Preferences.md), not a tab stop, the colors of the parent.

## Notes

- Call `SetAutoSize(false)` before `SetBounds()`: with `AutoSize`, the next change of the text sets the size again.
- A label that is anchored at the right does not move when its text gets longer. Use `SetAutoSize(false)` and `TEXTALIGN_RIGHT`.
- For a label that can be clicked like a link, add a handler to `Click`. It works on every control.
| `const char *TypeName()` | `"Label"`, for the form [as text](../Forms/FormDescription.md) |
