# SelectionBox

`Forms/SelectionBox.h`. The box that the user drags with the mouse around items to select them. It is no control: a control that displays items has one as a
member, and gives it the mouse. [ListView](ListView.md) has it already.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/STDLib.H"

#define ITEMS 5

class ItemView : public Control {
public:
	ItemView(void)
	{
		memset(this->bSelected, 0, sizeof(this->bSelected));
		memset(this->bBefore, 0, sizeof(this->bBefore));
		this->SetBackColor(COLOR_CONTENT);
	}

protected:
	virtual void OnPaint(Painter *pPainter)
	{
		Control::OnPaint(pPainter);
		for(int iItem = 0; iItem < ITEMS; iItem++)
		{
			pPainter->FillRect(ItemRect(iItem), this->bSelected[iItem] ? COLOR_SELECT : COLOR_BORDER);
		}
		this->Box.Paint(pPainter);
	}

	virtual void OnMouseDown(const MOUSEEVENT *pMouse)
	{
		if(pMouse->uChanged & MOUSEBUTTON_LEFT)
		{
			memcpy(this->bBefore, this->bSelected, sizeof(this->bBefore));
			this->Box.Press(pMouse->iX, pMouse->iY, (pMouse->uModifiers & KEYMOD_CTRL) != 0);
		}
	}

	virtual void OnMouseMove(const MOUSEEVENT *pMouse)
	{
		if(this->Box.Move(pMouse->iX, pMouse->iY))
		{
			for(int iItem = 0; iItem < ITEMS; iItem++)
			{
				this->bSelected[iItem] = this->Box.Selects(ItemRect(iItem), this->bBefore[iItem]);
			}
			this->Invalidate();
		}
	}

	virtual void OnMouseUp(const MOUSEEVENT *pMouse)
	{
		this->Box.End();
		this->Invalidate();
	}

private:
	static Rect ItemRect(int iItem) { return Rect(20 + iItem * 50, 40, 30, 30); }

	SelectionBox Box;
	bool bSelected[ITEMS];
	bool bBefore[ITEMS];
};

class BoxForm : public Form {
public:
	BoxForm(void)
	{
		this->SetText("SelectionBox");
		this->SetClientSize(290, 140);
		this->View.SetBounds(8, 8, 274, 124);
		this->Add(&this->View);
	}

private:
	ItemView View;
};

extern "C" int ApplicationMain(void)
{
	BoxForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void Press(int iX, int iY, bool bAdds)` | The button went down where there is no item to drag. With `bAdds`, usually for Ctrl, what was selected before stays, and the box takes out what it touches of that |
| `bool Move(int iX, int iY)` | The mouse moved. `true` if it is a box now: after 4 pixels, before that it is a click |
| `void End()` | The button was released |
| `bool IsPressed()`<br>`bool IsBox()`<br>`bool Adds()` | |
| `Rect Area()` | The box, a [Rect](../Forms/Painter.md#rect). Empty when there is none |
| `bool Selects(const Rect &rItem, bool bBefore)` | Should this item be selected now? `bBefore` is whether it was when the button went down |
| `void Paint(Painter *pPainter, int iScrolled = 0)` | Draws it, after the items |

A control that scrolls gives positions in all of what it displays, so with what is scrolled away above added to them, and the same number to `Paint()`. Then the
first corner of the box stays at its item.
