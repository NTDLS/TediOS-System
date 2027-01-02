# ListView

`Forms/ListView.h`. A list with columns. Everything of [Control](Control.md) works on it. For more columns or
many rows there is [DataGrid](DataGrid.md), and for rows that open to others [TreeList](TreeList.md).

## Example

```cpp
#include "Common/Forms/Forms.h"

class FruitForm : public Form {
public:
	FruitForm(void)
	{
		this->SetText("ListView");
		this->SetClientSize(300, 160);

		this->List.SetBounds(8, 8, 284, 144);
		this->List.AddColumn("Fruit", 0);			//0 gets the room that the others leave.
		this->List.AddColumn("Pieces", 80, true);	//Numbers are at the right.
		this->List.SetRowCount(2);
		this->List.SetCell(0, 0, "Apple");
		this->List.SetCell(0, 1, "12");
		this->List.SetCell(1, 0, "Pear");
		this->List.SetCell(1, 1, "7");
		this->List.RowActivated.Add(this, &FruitForm::OnRow);
		this->Add(&this->List);
	}

private:
	void OnRow(Component *pSender)
	{
		MessageBox::Show(this, this->List.Cell(this->List.SelectedRow(), 0), "You like");
	}

	ListView List;
};

extern "C" int ApplicationMain(void)
{
	FruitForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `int AddColumn(const char *sText, int iWidth, bool bRight = false)` | Returns its index. At most `LISTVIEW_MAX_COLUMNS` (10) |
| `void SetRowCount(int iRows)`<br>`int RowCount()` | New rows are empty |
| `void SetCell(int iRow, int iColumn, const char *sText)`<br>`const char *Cell(int iRow, int iColumn)` | The same text again draws nothing |
| `void SetColumnWidth(int iColumn, int iWidth)`<br>`int ColumnWidth(int iColumn)` | The user changes it by dragging the line in the head |
| `void SetScrollAcross(bool bScroll)` | A scroll bar at the bottom when the columns do not fit, and Left and Right scroll too. Dragging a line in the head then changes only the column at its left. Off at first |
| `void SetColumnReorder(bool bReorder)` | The user can drag a column to another place. The head then sorts when the button is released. Off at first |
| `int ColumnAt(int iPlace)`<br>`void MoveColumn(int iColumn, int iPlace)` | The column at a place, from the left, and moving one. The numbers of the columns stay the same. `MoveColumn()` raises no event |
| `void SetGridLines(bool bLines)` | Lines between the rows and the columns. Off at first |
| `void SetFullRowSelect(bool bFull)` | `false`: only the first column of a selected row is highlighted. On at first |
| `void SetColumnUnits(int iColumn)` | For a column at the right with numbers like `12 KB`: the units get a column of their own |
| `Rect ColumnArea(int iColumn)` | Its part of the head, in the control. Empty if there is no such column |
| `void SetRowIcon(int iRow, uint uIcon)` | An `ICON_*` before the first cell |
| `void SetRowImage(int iRow, const Image *pImage)` | A picture of 16 x 16 pixels instead of the icon. The list does not own it: it has to stay. `NULL` displays the icon again |
| `void SetRowDim(int iRow, bool bDim)` | Its text is gray, like that of a hidden file |
| `void SetRowTag(int iRow, uint uTag)`<br>`uint RowTag(int iRow)` | A number of the application for each row, like an id |
| `void SetCheckBoxes(bool bCheckBoxes)` | Each row starts with a check box |
| `void SetRowChecked(int iRow, bool bChecked)`<br>`bool RowChecked(int iRow)` | The check box of a row. Raises no event |
| `void SetSelectedRow(int iRow)`<br>`int SelectedRow()` | -1 for none |
| `void SetSingleClick(bool bSingle)` | One click on a row raises `RowActivated`, and the second one of a double click does not do so again. Ctrl+click and Shift+click still only select. Off at first |
| `void SetMultiSelect(bool bMulti)` | More than one row can be selected, like in a [ListBox](ListBox.md), and with a [box](SelectionBox.md) that is dragged beside the text of the first column. `SelectedRow()` is then the current row |
| `bool IsSelected(int iRow)`<br>`int SelectedCount()`<br>`void SelectAll()` | |
| `void SetRowSelected(int iRow, bool bSelected)`<br>`void SetCurrentRow(int iRow)` | With more than one, for rows that were sorted again. Raise no event |
| `int DropRow()` | During `DragOver` and `DragDrop`: the row under the mouse, or -1. See [Drag and drop](../Forms/DragAndDrop.md) |
| `void SelectTag(uint uTag)` | Selects the row with this tag, for rows that were sorted again. Does not scroll |
| `void EnsureVisible(int iRow)` | Scrolls to it |
| `void SetSort(int iColumn, bool bDown)`<br>`int SortColumn()`<br>`bool SortDown()` | The arrow in the head. The application sorts the rows |

| Event | When |
|---|---|
| `SelectedRowChanged` | The selection or the current row changed |
| `RowActivated` | A double click on a row, or Enter. A single click after `SetSingleClick(true)` |
| `RowCheckChanged` | The user clicked the check box of `SelectedRow()`, or pressed Space |
| `SortClicked` | A click on the head of a column: sort by `SortColumn()` and `SortDown()` |
| `ColumnResized` | The user dragged a line in the head, and released it |
| `ColumnMoved` | The user dragged a column to another place, and released it |

A letter selects the next row that starts with it.

`Source\Apps\TaskMan` displays a list that changes every second, `Source\Apps\Startup` one with check boxes, and `Source\Apps\Explore` one with icons and more than one selected row.

## From Control

`ListView` is a [Control](Control.md), so it also has these. The links say what they do.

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
| `const char *TypeName()` | `"ListView"`, for the form [as text](../Forms/FormDescription.md) |
