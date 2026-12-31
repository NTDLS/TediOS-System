# TreeList

`Forms/TreeList.h`. Rows with columns, like in [ListView](ListView.md), where a row can open to the rows below it, like in [TreeView](TreeView.md). Everything
of [Control](Control.md) works on it.

A row is only filled when the user opens it. So it can be used for something large or without an end, like the values in a debugger, where a pointer can point to an object
with a pointer to the first one.

## Example

```cpp
#include "Common/Forms/Forms.h"

class FolderForm : public Form {
public:
	FolderForm(void)
	{
		this->SetText("TreeList");
		this->SetClientSize(360, 200);

		this->List.SetBounds(8, 8, 344, 184);
		this->List.AddColumn("Name", 0);		//0 gets the room that the others leave.
		this->List.AddColumn("Attributes", 100);
		this->List.RowToggled.Add(this, &FolderForm::OnToggled);
		this->Add(&this->List);

		const int iRow = this->List.InsertRow(0, 0, NULL);
		this->List.SetCell(iRow, 0, "Fruit");
		this->List.SetExpandable(iRow, true);
	}

private:
	void OnToggled(Component *pSender)
	{
		const int iRow = this->List.ToggledRow();
		if(this->List.IsExpanded(iRow))
		{
			const int iChild = this->List.InsertRow(iRow + 1, this->List.RowLevel(iRow) + 1, NULL);
			this->List.SetCell(iChild, 0, "Apple");
			this->List.SetCell(iChild, 1, "Red");
		}
	}

	TreeList List;
};

extern "C" int ApplicationMain(void)
{
	FolderForm Main;
	return Application::Run(&Main);
}
```

## Members

The rows are counted from 0, in the order in which they are displayed. A row belongs to the closest one above it with a smaller level.

| Member | What it does |
|---|---|
| `int AddColumn(const char *sText, int iWidth)` | Returns its index. At most `TREELIST_MAX_COLUMNS` (6). The user can drag their borders |
| `int InsertRow(int iBefore, int iLevel, void *pTag)` | Returns its index. `RowCount()` puts it at the end. Level 0 is the outermost |
| `void RemoveRows(int iFrom, int iCount)`<br>`void Clear()` | The tags are for the application to free |
| `int RowCount()`<br>`void *RowTag(int iRow)`<br>`int RowLevel(int iRow)` | |
| `void SetCell(int iRow, int iColumn, const char *sText)`<br>`const char *Cell(int iRow, int iColumn)` | Text of any length. What does not fit ends in `...` |
| `void SetExpandable(int iRow, bool bExpandable)` | It has a `+` |
| `void Expand(int iRow)`<br>`void Collapse(int iRow)`<br>`bool IsExpanded(int iRow)` | The first two raise `RowToggled` |
| `int RowsBelow(int iRow)` | How many rows are displayed below it, because it is open |
| `void SetMarked(int iRow, int iColumn)` | The text of this column has the color of errors, for something that has changed. -1 for none |
| `void SetDim(int iRow, int iColumn, bool bDim)` | The text of this cell is gray, for something that is not important |
| `void SetButton(int iRow, int iColumn, TREELISTBUTTON eButton)` | A small button in this cell while the row is selected, for a choice or a dialog. A row has at most one, see below |
| `void SetSelectedRow(int iRow)`<br>`int SelectedRow()` | -1 for none |
| `void SetTopRow(int iRow)`<br>`int TopRow()`<br>`void EnsureVisible(int iRow)` | Scrolls |
| `void SetEditable(int iColumn, bool bEditable)` | The user can type in this column |
| `void Edit(int iRow, int iColumn)` | Displays the box to type in |
| `EditTarget *Editor()` | The box as an `EditTarget`, for the items *Cut*, *Copy* and *Paste* of a menu. `NULL` when nothing is edited |
| `void SetColumnWidth(int iColumn, int iWidth)` | 0 gets what is left |
| `int WantedWidth(int iColumn)` | So that the widest text in it fits |
| `void SetHead(bool bShow)` | The names of the columns, displayed at first. Without them, the user can not drag the borders |
| `int WantedHeight(int iRows)` | So that so many rows fit |
| `Rect ColumnArea(int iColumn)` | Its part of the head, in the control. Empty if there is no such column |
| `Rect CellArea(int iRow, int iColumn)` | Where a cell is in the control, for a menu under it |

| `TREELISTBUTTON` | The button |
|---|---|
| `TREELISTBUTTON_NONE` | There is none |
| `TREELISTBUTTON_ARROW` | An arrow down. A double click on the cell clicks it too, and the user can still type |
| `TREELISTBUTTON_MORE` | `...`. A double click on the cell edits it |
| `TREELISTBUTTON_ONLY` | `...`, and the user can not type in the cell |

| Member | During which event |
|---|---|
| `int ToggledRow()` | `RowToggled`: the row that was opened or closed |
| `int ButtonRow()` | `ButtonClicked`: the row of the button |
| `int EditedRow()`<br>`int EditedColumn()`<br>`const char *EditedText()` | `CellEdited`: the cell, and what the user has typed. The text is only good until the event is over |

| Event | When |
|---|---|
| `RowToggled` | `ToggledRow()` was opened or closed. When it was opened, insert its rows. When it was closed, they are removed after the event |
| `SelectedRowChanged` | Another row was selected |
| `RowActivated` | A double click or Enter, where nothing can be edited |
| `CellEdited` | The user has typed `EditedText()` for `EditedRow()` and `EditedColumn()`. The cell stays as it is, unless the application changes it |
| `ButtonClicked` | The button of `ButtonRow()` was clicked. Show the menu or the dialog, and change the cell |
| `EditEnded` | The box for typing had the focus until now. The list has it again, if it is a tab stop |

| Key | What it does |
|---|---|
| Right, Left | Opens and closes a row, or goes to the first row below it and to the one that it belongs to |
| F2, a letter, or a double click | Edits. Enter takes the text, Escape does not |
| Alt+Down | Clicks the button of the row |

*Variables* and *Watch* of [Visual Dev](../Guide/VisualDev.md#debugging) are made with it, see `Source\Apps\VisualDev\IDE\Source\ValueList.cpp` in the repository `TightOS-VisualDev`.

## From Control

`TreeList` is a [Control](Control.md), so it also has these. The links say what they do.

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
| `const char *TypeName()` | `"TreeList"`, for the form [as text](../Forms/FormDescription.md) |
