# ToolButton

`Forms/ToolButton.h`. A large button with its picture above its text, like the row at the top of Secure Archive. It is flat until the mouse is
over it, and then the square around the picture is sunken. Only that square is the button: a click on the text does nothing. It does not
get the focus. For small pictures in a row there is [ToolBar](ToolBar.md), and for a button with a picture beside its text
[Button](Button.md). Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Resources.h"

class ToolButtonForm : public Form {
public:
	ToolButtonForm(void)
	{
		this->SetText("ToolButton");
		this->SetClientSize(200, 100);

		this->Open.SetText("Open");
		this->Open.SetBounds(16, 16, 64, 69);
		this->Open.SetImage(Resources::Computer.GetImage());
		this->Open.Click.Add(this, &ToolButtonForm::OnOpen);
		this->Add(&this->Open);
	}

private:
	void OnOpen(Component *pSender) { this->SetText("Opened"); }

	ToolButton Open;
};
```

## Functions

| Function | What it does |
|---|---|
| `SetImage(pImage)` | The picture. Not owned: it has to stay, like one of `Resources`. `NULL` for none |
| `SetDisabledImage(pImage)` | The picture while the button is disabled. Without one the other is displayed |
| `SetFaceSize(iSize)` | The size of the square of the picture, 50 by default. The text is below it |
| `FaceSize()` | That size |

The event is `Click`, from [Control](Control.md).

## In Visual Dev

It is in the toolbox of the forms designer, with the properties `Image` or `Icon`, `DisabledImage` or `DisabledIcon`, and `FaceSize`.
