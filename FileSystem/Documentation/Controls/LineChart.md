# LineChart

`Forms/LineChart.h`. A value that changes with the time, like how busy the CPU is. The newest value is at the right. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class ChartForm : public Form {
public:
	ChartForm(void)
	{
		this->SetText("LineChart");
		this->SetClientSize(300, 120);

		this->Chart.SetText("Seconds");			//At the top left.
		this->Chart.SetBounds(8, 8, 284, 104);
		this->Add(&this->Chart);

		this->Clock.SetInterval(250);
		this->Clock.Tick.Add(this, &ChartForm::OnTick);
		this->Clock.Start();
	}

private:
	void OnTick(Component *pSender) { this->Chart.AddValue(GetTickCount() / 60 % LINECHART_FULL); }

	LineChart Chart;
	Timer Clock;
};

extern "C" int ApplicationMain(void)
{
	ChartForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void AddValue(int iValue)` | 0 to `LINECHART_FULL` (1000). The others move to the left. It remembers `LINECHART_VALUES` (400) |
| `void SetText(const char *sText)`<br>`const char *Text()` | What it displays, at the top left |
| `int LastValue()` | The newest one |
| `void SetValueText(const char *sText)` | The text at the top right. Without it, that is the last value in percent |

## From Control

`LineChart` is a [Control](Control.md), so it also has these. The links say what they do.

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
| `const char *TypeName()` | `"LineChart"`, for the form [as text](../Forms/FormDescription.md) |
