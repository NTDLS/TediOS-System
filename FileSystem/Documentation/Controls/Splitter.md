# Splitter

`Forms/Splitter.h`. A bar between two controls, that the user drags to give one of them more room. Everything of [Control](Control.md) works
on it. It does not move anything itself, not even the bar: the form does that when it is dragged.

## Example

```cpp
#include "Common/Forms/Forms.h"

class SplitForm : public Form {
public:
	SplitForm(void)
	{
		this->iListWidth = 120;
		this->SetText("Splitter");
		this->SetClientSize(400, 200);
		this->Bar.SetLimits(60, 300);
		this->Bar.Moved.Add(this, &SplitForm::OnBar);
		this->Add(&this->List);
		this->Add(&this->Bar);
		this->Add(&this->Editor);
		this->PlaceControls();
	}

private:
	void OnBar(Component *pSender)
	{
		this->iListWidth = this->Bar.Position();
		this->PlaceControls();
	}

	void PlaceControls(void)
	{
		const int iRight = this->iListWidth + SPLITTER_SIZE;
		this->List.SetBounds(0, 0, this->iListWidth, 200);
		this->Bar.SetBounds(this->iListWidth, 0, SPLITTER_SIZE, 200);
		this->Editor.SetBounds(iRight, 0, 400 - iRight, 200);
	}

	int iListWidth;
	ListBox List;
	Splitter Bar;
	TextEditor Editor;
};

extern "C" int ApplicationMain(void)
{
	SplitForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `Splitter(bool bVertical = true)` | A vertical bar is dragged to the left and right, the other one up and down |
| `void SetLimits(int iMinimum, int iMaximum)` | Of `Position()` |
| `int Position()` | Where it was dragged to: its left or top side, in the parent |

| Event | When |
|---|---|
| `Moved` | It was dragged. Raised again and again while the mouse moves |

`SPLITTER_SIZE` is 6 pixels.

## From Control

`Splitter` is a [Control](Control.md), so it also has these. The links say what they do.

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
| `const char *TypeName()` | `"Splitter"`, for the form [as text](../Forms/FormDescription.md) |
