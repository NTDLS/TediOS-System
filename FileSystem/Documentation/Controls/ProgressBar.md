# ProgressBar

`Forms/ProgressBar.h`. Displays how far something is. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class ProgressForm : public Form {
public:
	ProgressForm(void)
	{
		this->SetText("ProgressBar");
		this->SetClientSize(300, 90);

		this->Progress.SetBounds(16, 16, 268, 20);
		this->Progress.SetRange(0, 50);
		this->Progress.SetShowText(true);
		this->Add(&this->Progress);

		this->Start.SetText("Start");
		this->Start.SetLocation(196, 50);
		this->Start.Click.Add(this, &ProgressForm::OnStart);
		this->Add(&this->Start);

		this->Step.SetInterval(50);
		this->Step.Tick.Add(this, &ProgressForm::OnStep);
	}

private:
	void OnStart(Component *pSender)
	{
		this->Progress.SetValue(0);
		this->Step.Start();
	}

	void OnStep(Component *pSender)
	{
		this->Progress.SetValue(this->Progress.Value() + 1);
		if(this->Progress.Value() == this->Progress.Maximum())
		{
			this->Step.Stop();
		}
	}

	ProgressBar Progress;
	Button Start;
	Timer Step;
};

extern "C" int ApplicationMain(void)
{
	ProgressForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetRange(int iMinimum, int iMaximum)` | What empty and full are. 0 and 100 by default |
| `int Minimum()`<br>`int Maximum()` | The range |
| `void SetValue(int iValue)`<br>`int Value()` | How far it is. Kept inside the range |
| `void SetShowText(bool bShow)` | Writes the percentage in the middle. `false` by default |

## During long work

Nothing is drawn while a handler runs. In a loop that takes long, call `Application::Update()` after `SetValue()`:

```cpp
for(int iFile = 0; iFile < iCount; iFile++)
{
	CopyOne(iFile);
	this->Progress.SetValue(iFile + 1);
	Application::Update();		//Draws it now. Input still waits.
}
```

## From Control

`ProgressBar` is a [Control](Control.md), so it also has these. The links say what they do.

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

20 pixels high, not a tab stop.

The green of the bar is `COLOR_PROGRESS` of the [theme](../Guide/Themes.md).
| `const char *TypeName()` | `"ProgressBar"`, for the form [as text](../Forms/FormDescription.md) |
