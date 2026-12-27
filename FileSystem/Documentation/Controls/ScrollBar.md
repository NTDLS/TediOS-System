# ScrollBar

`Forms/ScrollBar.h`. A bar with a thumb, for a control that displays part of something larger. `ListBox`, `TreeView`, `TextEditor`,
`ImageBox` and `ConsoleView` have their own. Everything of [Control](Control.md) works on it.

The value goes from 0 to `Maximum() - Page()`. `Maximum()` is how much there is, in lines or pixels, and `Page()` how much can be seen at
once.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/sprintf.H"

#define LINE_COUNT 100

//Displays a hundred lines, and only draws those that can be seen.
class LinesView : public Control {
public:
	LinesView(void)
	{
		this->SetBackColor(COLOR_CONTENT);
		this->Bar.Scroll.Add(this, &LinesView::OnScroll);
		this->Add(&this->Bar);
	}

protected:
	virtual void OnResize(void)
	{
		this->Bar.SetBounds(this->iWidth - SCROLLBAR_SIZE, 0, SCROLLBAR_SIZE, this->iHeight);
		this->Bar.SetRange(LINE_COUNT, this->iHeight / Painter::LineHeight());
		this->Bar.SetVisible(this->Bar.IsNeeded());
		Control::OnResize();
	}

	virtual void OnPaint(Painter *pPainter)
	{
		Control::OnPaint(pPainter);
		for(int iRow = 0; iRow * Painter::LineHeight() < this->iHeight && this->Bar.Value() + iRow < LINE_COUNT; iRow++)
		{
			char sText[32];
			snprintf(sText, sizeof(sText), "Line %d", this->Bar.Value() + iRow + 1);
			pPainter->DrawText(4, iRow * Painter::LineHeight(), sText, this->ForeColor());
		}
	}

	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse)
	{
		this->Bar.SetValue(this->Bar.Value() + Application::Prefs()->WheelLines() * pMouse->iWheel);
		this->Invalidate();			//SetValue() does not raise Scroll.
		return true;
	}

private:
	void OnScroll(Component *pSender) { this->Invalidate(); }

	ScrollBar Bar;
};

class ScrollForm : public Form {
public:
	ScrollForm(void)
	{
		this->SetText("ScrollBar");
		this->SetClientSize(260, 200);
		this->Lines.SetBounds(0, 0, 260, 200);
		this->Lines.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Add(&this->Lines);
	}

private:
	LinesView Lines;
};

extern "C" int ApplicationMain(void)
{
	ScrollForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `ScrollBar(bool bVertical = true)` | `false` in the constructor makes a horizontal one. As a member: `: Across(false)` in the initializer list of your constructor |
| `void SetRange(int iMaximum, int iPage)` | How much there is, and how much can be seen |
| `int Maximum()`<br>`int Page()` | Those two |
| `bool IsNeeded()` | Not everything can be seen: `Maximum() > Page()` |
| `void SetValue(int iValue)`<br>`int Value()` | The first line or pixel that is displayed. Kept inside the range. Does not raise `Scroll` |
| `void SetSmallChange(int iChange)`<br>`int SmallChange()` | What an arrow does. 1 by default |
| `Scroll` | Event: the user changed `Value()` |

## Mouse

| Input | What it does |
|---|---|
| An arrow | One `SmallChange()` |
| Beside the thumb | One `Page()` |
| Dragging the thumb | Any value |
| The wheel over it | `SmallChange()` for each of the [`wheelLines`](../API/Preferences.md), 3 by default |

## From Control

`ScrollBar` is a [Control](Control.md), so it also has these. The links say what they do.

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

Vertical, 16 x 100 pixels, or 100 x 16 for a horizontal one. Not a tab stop.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `SCROLLBAR_SIZE` | `ScrollBar.h` | 16 | The width of a vertical one, the height of a horizontal one |
| `ARROW_SIZE` | `ScrollBar.cpp` | `SCROLLBAR_SIZE` | The length of the part with an arrow |
| `MIN_THUMB` | `ScrollBar.cpp` | 12 | The thumb never gets shorter than this, however much there is |
| `const char *TypeName()` | `"ScrollBar"`, for the form [as text](../Forms/FormDescription.md) |
