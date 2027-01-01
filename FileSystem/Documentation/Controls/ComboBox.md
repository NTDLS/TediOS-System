# ComboBox

`Forms/ComboBox.h`. Displays the item that is chosen, and opens a list of them all to choose another. With `SetEditable(true)` the user
can also type a text of their own. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class ComboForm : public Form {
public:
	ComboForm(void)
	{
		this->SetText("ComboBox");
		this->SetClientSize(260, 120);

		this->Color.SetLocation(16, 16);
		this->Color.Add("White", (void *)COLOR_CONTENT);
		this->Color.Add("Blue", (void *)RGB(150, 180, 240));
		this->Color.Add("Green", (void *)RGB(160, 220, 160));
		this->Color.SetSelectedIndex(0);
		this->Color.SelectedIndexChanged.Add(this, &ComboForm::OnColor);
		this->Add(&this->Color);

		this->Sample.SetBounds(16, 56, 228, 48);
		this->Sample.SetBorderStyle(PANELBORDER_LINE);
		this->Sample.SetBackColor(COLOR_CONTENT);
		this->Add(&this->Sample);
	}

private:
	void OnColor(Component *pSender)
	{
		const int iItem = this->Color.SelectedIndex();
		if(iItem >= 0)
		{
			this->Sample.SetBackColor((uint)(uintptr_t)this->Color.ItemTag(iItem));
		}
	}

	ComboBox Color;
	Panel Sample;
};

extern "C" int ApplicationMain(void)
{
	ComboForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `int Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE)` | Adds an item at the end, and returns its index. The text is copied |
| `void Remove(int iIndex)`<br>`void Clear()` | Removes one item, or all |
| `int Count()` | How many there are |
| `const char *ItemText(int iIndex)` | The text of an item, `""` if there is no such item |
| `void *ItemTag(int iIndex)` | What was given as `pTag` |
| `int IndexOf(const char *sText)` | The index of the item with this text, -1 if there is none. Capitals do not matter |
| `void SetSelectedIndex(int iIndex)`<br>`int SelectedIndex()` | The item that is chosen, -1 for none |
| `const char *SelectedText()` | Its text, `""` for none |
| `void SetEditable(bool bEditable)`<br>`bool Editable() const` | A text can be typed. `Text()` is what is there and `SetText(sText)` changes it. Choosing an item puts its text there, and `SelectedIndex()` is -1 while the text is a typed one. `TextChanged` is raised for each change. Off at first |
| `void SelectAll()` | Selects all of the text of an editable one |
| `bool Focus()` | Of an editable one, the text gets the keys |
| `void Open()`<br>`void CloseList()`<br>`bool IsOpen()` | The list |
| `SelectedIndexChanged` | Event: another item was chosen, by the user or by the application |

The icons are the `ICON_*` of [Painter](../Forms/Painter.md#icons).

## Keys and mouse

| Input | What it does |
|---|---|
| A click, F4, Alt+Down | Opens the list |
| Up, Down, Home, End | Chooses without opening it |
| The wheel | Chooses the previous or next one, while the control has the focus |

In an editable one Home and End move in the text, and a click in the text does not open the list.

In the open list:

| Input | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End, a letter | Moves the selection |
| Enter, Tab, a click | Takes the item |
| Escape, F4, Alt+Up, a click somewhere else | Closes the list, and keeps the old choice |

## From Control

`ComboBox` is a [Control](Control.md), so it also has these. The links say what they do.

| For | Members |
|---|---|
| [Text, displayed by an editable one](Control.md#state) | `SetText(sText)`, `Text()` |
| [Position and size](Control.md#position-and-size) | `SetBounds(iX, iY, iWidth, iHeight)`, `Bounds()`, `SetLocation(iX, iY)`, `Left()`, `Top()`, `SetSize(iWidth, iHeight)`, `Width()`, `Height()`, `SetAnchor(uAnchor)`, `Anchor()`, `ClientRect()`, `ClientWidth()`, `ClientHeight()`, `FormX()`, `FormY()` |
| [Displayed and enabled](Control.md#state) | `SetVisible(bVisible)`, `Visible()`, `IsShown()`, `SetEnabled(bEnabled)`, `Enabled()` |
| [Colors](Control.md#state) | `SetBackColor(uColor)`, `BackColor()`, `SetForeColor(uColor)`, `ForeColor()` |
| [Anything of the application](Control.md#state) | `SetTag(pTag)`, `Tag()` |
| [Focus](Control.md#focus-and-input) | `SetTabStop(bTabStop)`, `TabStop()`, `CanFocus()`, `Focus()`, `Focused()` |
| [Clicks and the mouse](Control.md#focus-and-input) | `PerformClick()`, `SetContextMenu(pMenu)`, `GetContextMenu()`, `SetMouseThrough(bThrough)`, `MouseThrough()` |
| [Drag and drop](Control.md#focus-and-input) | `SetAllowDrop(bAllow)`, `AllowDrop()`, `SetAllowDropFiles(bAllow)`, `AllowDropFiles()` |
| [Parent and children](Control.md#parent-and-children) | `Parent()`, `FindForm()` |
| [Drawing it again](Control.md#drawing) | `Invalidate()`, `Invalidate(rArea)` |
| [Events](Control.md#events) | `Click`, `DoubleClick`, `TextChanged`, `Resize`, `GotFocus`, `LostFocus`, `ItemDrag`, `DragOver`, `DragLeave`, `DragDrop` |

## Defaults

160 x 24 pixels, a tab stop, nothing chosen. The list opens below the control, or above it when there is no room.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `COMBOBOX_MAX_ROWS` | `ComboBox.h` | 8 | The most items that the open list displays at once. It scrolls when there are more |
| `ARROW_WIDTH` | `ComboBox.cpp` | 20 | The width of the part with the arrow |
| `REOPEN_TIME` | `ComboBox.cpp` | 250 | Milliseconds. A click on the control that closed the list does not open it again within this time |
| `const char *TypeName()` | `"ComboBox"`, for the form [as text](../Forms/FormDescription.md) |
