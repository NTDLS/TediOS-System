# Slider

`Forms/Slider.h`. A line with a knob, to choose a value that does not have to be exact, like a volume. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/sprintf.H"

class SliderForm : public Form {
public:
	SliderForm(void)
	{
		this->SetText("Slider");
		this->SetClientSize(260, 80);
		this->Size.SetBounds(12, 12, 236, 24);
		this->Size.SetRange(8, 72);
		this->Size.SetSteps(1, 8);
		this->Size.SetValue(12);
		this->Size.Changed.Add(this, &SliderForm::OnSize);
		this->Shown.SetLocation(16, 46);
		this->Add(&this->Size);
		this->Add(&this->Shown);
		this->OnSize(this);
	}

private:
	void OnSize(Component *pSender)
	{
		char sText[32];
		snprintf(sText, sizeof(sText), "%d pixels", this->Size.Value());
		this->Shown.SetText(sText);
	}

	Slider Size;
	Label Shown;
};

extern "C" int ApplicationMain(void)
{
	SliderForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetRange(int iMinimum, int iMaximum)` | 0 to 100 by default |
| `int Minimum()`<br>`int Maximum()` | Those two |
| `void SetSteps(int iSmall, int iLarge)` | What the keys and the wheel do. 1 and 10 by default |
| `void SetValue(int iValue)`<br>`int Value()` | Kept inside the range. Does not raise the events |
| `bool IsDragging()` | The user holds the knob. A timer that moves it has to wait then |
| `Changed` | Event: the user changed `Value()`, also for every bit that the knob is dragged |
| `Chosen` | Event: the user is done. Once after dragging, and after each key. For what takes long, like going to a place in a file |

## Keys and mouse

| Input | What it does |
|---|---|
| A click on the line | The knob goes there, and can be dragged |
| Left, Down and Right, Up | A small step back or forward |
| The wheel over it | A small step, up is more |
| Page Down, Page Up | A large step |
| Home, End | The smallest and the largest value |

## From Control

`Slider` is a [Control](Control.md), so it also has these. The links say what they do.

| For | Members |
|---|---|
| [Text, not displayed by this control](Control.md#state) | `SetText(sText)`, `Text()` |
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

160 x 24 pixels, 0. A tab stop.
| `const char *TypeName()` | `"Slider"`, for the form [as text](../Forms/FormDescription.md) |
