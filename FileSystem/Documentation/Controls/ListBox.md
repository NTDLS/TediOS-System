# ListBox

`Forms/ListBox.h`. A list of lines to choose one or more from. Each item has a text, and can have an icon, a detail at the right, and a
tag. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/sprintf.H"

class ListForm : public Form {
public:
	ListForm(void)
	{
		this->SetText("ListBox");
		this->SetClientSize(300, 220);

		this->List.SetBounds(12, 12, 276, 160);
		this->List.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->List.SetMultiSelect(true);
		this->List.Add("Games", NULL, ICON_DIRECTORY);
		int iItem = this->List.Add("Readme.txt", NULL, ICON_FILE);
		this->List.SetItemDetail(iItem, "12 KB");
		iItem = this->List.Add("Calc.bxe", NULL, ICON_APPLICATION);
		this->List.SetItemDetail(iItem, "96 KB");
		this->List.SelectedIndexChanged.Add(this, &ListForm::OnSelected);
		this->List.ItemActivated.Add(this, &ListForm::OnOpen);		//A double click, or Enter.
		this->Add(&this->List);

		this->Info.SetLocation(12, 188);
		this->Info.SetAnchor(ANCHOR_LEFT | ANCHOR_BOTTOM);
		this->Info.SetText("Nothing selected");
		this->Add(&this->Info);
	}

private:
	void OnSelected(Component *pSender)
	{
		char sText[64];
		snprintf(sText, sizeof(sText), "%d selected", this->List.SelectedCount());
		this->Info.SetText(sText);
	}

	void OnOpen(Component *pSender)
	{
		MessageBox::Show(this, this->List.SelectedText(), "Open", MB_OK, ICON_INFORMATION);
	}

	ListBox List;
	Label Info;
};

extern "C" int ApplicationMain(void)
{
	ListForm Main;
	return Application::Run(&Main);
}
```

## Items

| Member | What it does |
|---|---|
| `int Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE)` | Adds an item at the end, and returns its index. The text is copied |
| `int Insert(int iIndex, const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE)` | Adds it before another one |
| `void Remove(int iIndex)`<br>`void Clear()` | Removes one item, or all. The application frees what the tags point to |
| `int Count()` | How many there are |
| `const char *ItemText(int iIndex)`<br>`void SetItemText(int iIndex, const char *sText)` | The text. `""` if there is no such item |
| `void SetItemDetail(int iIndex, const char *sDetail)` | A text at the right, like the size of a file. `NULL` for none |
| `void SetAlignUnits(bool bAlign)` | The details are numbers with a unit, like those of `FileSizeText()`: the units get a column of their own, and the numbers end at it. `false` by default |
| `void *ItemTag(int iIndex)`<br>`void SetItemTag(int iIndex, void *pTag)` | Any pointer, for the application |
| `void SetItemIcon(int iIndex, uint uIcon)` | `ICON_NONE`, `ICON_DIRECTORY`, `ICON_FILE`, `ICON_APPLICATION`, `ICON_DISK`, `ICON_CD` or `ICON_TRASH` |
| `void SetItemImage(int iIndex, const Image *pImage)` | A picture in place of the icon, like that of a [resource](../Guide/Resources.md), drawn in 16 x 16 pixels. It is not copied: it must stay as long as the item. `NULL` for none |
| `int IndexOf(const char *sText)` | The index of the item with this text, -1 if there is none. Capitals do not matter |

`LISTITEM` is how the list keeps an item. Applications use the functions above instead.

## Selection

| Member | What it does |
|---|---|
| `void SetSelectedIndex(int iIndex)` | Selects only this one. -1 for none |
| `int SelectedIndex()` | The selected item, or -1. With `SetMultiSelect(true)`: the current item, the one with the focus, which is not always a selected one |
| `const char *SelectedText()` | Its text, `""` for none |
| `void SetMultiSelect(bool bMulti)`<br>`bool MultiSelect()` | More than one item can be selected. `false` by default |
| `bool IsSelected(int iIndex)` | Whether this one is selected. Works in both modes |
| `void SetItemSelected(int iIndex, bool bSelected)` | Selects or unselects one, the others stay |
| `int SelectedCount()` | How many are selected |
| `void SelectAll()`<br>`void ClearSelection()` | All or none |

All selected items:

```cpp
for(int iItem = 0; iItem < this->List.Count(); iItem++)
{
	if(this->List.IsSelected(iItem))
	{
		printf("%s\n", this->List.ItemText(iItem));
	}
}
```

## Looks

| Member | What it does |
|---|---|
| `void EnsureVisible(int iIndex)` | Scrolls so that this item can be seen |
| `void SetBorder(bool bBorder)` | The line around it. `true` by default |
| `int RowHeight()` | The height of an item, `UI_ROW_HEIGHT` (18) |
| `int ItemWidth(int iIndex)` | The pixels that the row needs, with the picture and the detail |
| `int DropIndex()` | During `DragOver` and `DragDrop`: the item under the mouse, or -1. See [Drag and drop](../Forms/DragAndDrop.md) |

## Events

| Event | When |
|---|---|
| `SelectedIndexChanged` | The selection or the current item changed, also by the application |
| `ItemActivated` | A double click on an item, or Enter. `SelectedIndex()` is the item |

## Keys and mouse

| Input | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End | Moves the selection |
| A letter | The next item that starts with it |
| Enter | Raises `ItemActivated`. If that has no handler, the key goes to the form and its `AcceptButton` |
| The wheel | Scrolls |
| Ctrl+click | Adds or removes an item (multi-select) |
| Shift+click, Shift with the arrows | Selects from the item clicked before (multi-select) |
| Ctrl+Shift+click | The same, and keeps what was selected (multi-select) |
| Ctrl+A | Selects all (multi-select) |
| Ctrl+Space | Adds or removes the current item (multi-select) |

## From Control

`ListBox` is a [Control](Control.md), so it also has these. The links say what they do.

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
| [Parent and children](Control.md#parent-and-children) | `Parent()`, `FindForm()` |
| [Drawing it again](Control.md#drawing) | `Invalidate()`, `Invalidate(rArea)` |
| [Events](Control.md#events) | `Click`, `DoubleClick`, `TextChanged`, `Resize`, `GotFocus`, `LostFocus`, `ItemDrag`, `DragOver`, `DragLeave`, `DragDrop` |

## Defaults

160 x 120 pixels, a border, a tab stop, `COLOR_CONTENT`. A [ScrollBar](ScrollBar.md) is displayed when not all items fit.

## Constants

Private, in `ListBox.cpp`:

How an item is kept, a `LISTITEM`. Applications use the functions above:

| Member | Meaning |
|---|---|
| `char *sText`<br>`char *sDetail` | The text, and the one at the right. `sDetail` is `NULL` if it has none |
| `void *pTag` | For the application |
| `uint uIcon`<br>`const Image *pImage` | An `ICON_*`, or the picture in place of it. `pImage` is `NULL` if it has none |
| `bool bSelected` | With `SetMultiSelect(true)` |

| Constant | Value | Meaning |
|---|---|---|
| `TEXT_LEFT` | 4 | Pixels between the left edge and the icon, or the text without an icon |
| `ICON_GAP` | 4 | Pixels between the icon and the text |
| `SELECT_ONLY` | 0 | How `Select()` changes the selection: only the new item |
| `SELECT_RANGE` | 1 | From the item clicked before to the new one, nothing else |
| `SELECT_RANGE_ADD` | 2 | That range as well as what was selected |
| `SELECT_TOGGLE` | 3 | Adds or removes the new item |
| `SELECT_CURRENT` | 4 | Only moves the focus, the selection stays |
| `const char *TypeName()` | `"ListBox"`, for the form [as text](../Forms/FormDescription.md) |
