////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_LISTVIEW_H_
#define _FORMS_LISTVIEW_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ListView: a list with columns, like the applications of the Task Manager. A click on the head of a column raises SortClicked: the
        application sorts its rows, the list only displays the arrow.

            this->List.AddColumn("Name", 0);		//0 gets the room that the others leave.
            this->List.AddColumn("Size", 80, true);
            ...
            this->List.SetRowCount(iFiles);
            this->List.SetCell(iRow, 0, "Readme.txt");
            this->List.SetCell(iRow, 1, "12 KB");

    The user can drag the line between two columns of the head. SetColumnUnits() is for a column of numbers with a unit, like "12 KB": the
        units get a column of their own.

    With SetMultiSelect(true) more than one row can be selected, like the items of a ListBox: SelectedRow() is then the current row, the one
        with the focus, and IsSelected() tells which are selected. Rows can be dragged (ItemDrag), and things can be dropped on them. Beside the
        text of the first column, on a row that is not selected, the mouse drags a box around the rows to select them.

    With SetScrollAcross(true) columns that are wider than the list together are reached with a scroll bar at the bottom, and dragging a line in
        the head changes only the column at its left. SetColumnReorder() lets the user drag a column to another place: the numbers of the columns
        stay the same. SetGridLines() draws lines between the cells, and with SetFullRowSelect(false) only the first cell of a selected row is
        highlighted.

    With SetCheckBoxes(true) each row starts with a check box. A click on it, or Space, changes it and raises RowCheckChanged for the selected row.

    Setting a cell to the text that it has already draws nothing, so all rows can be set again every second. The selection stays
        at the row with the same tag, if the application gives each row a tag of its own.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Control.h"
#include "ScrollBar.h"
#include "SelectionBox.h"
#include "Timer.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class Image;

#define LISTVIEW_MAX_COLUMNS	10

class ListView : public Control {
public:
	virtual const char *TypeName(void) { return "ListView"; }
	ListView(void);
	virtual ~ListView(void);

	int AddColumn(const char *sText, int iWidth, bool bRight = false);	//Returns its index. bRight is for numbers.
	void SetRowCount(int iRows);			//New ones are empty.
	int RowCount(void) { return this->iRows; }
	void SetCell(int iRow, int iColumn, const char *sText);
	const char *Cell(int iRow, int iColumn);	//"" if there is none.
	int ColumnWidth(int iColumn);			//In pixels, now.
	Rect ColumnArea(int iColumn);			//Its part of the head, in the control. Empty if there is no such column.
	void SetColumnWidth(int iColumn, int iWidth);
	void SetColumnUnits(int iColumn);
	void SetScrollAcross(bool bScroll);		//A scroll bar at the bottom when the columns do not fit. Off at first.
	void SetColumnReorder(bool bReorder);	//The user can drag columns to another place. Off at first.
	int ColumnAt(int iPlace);				//The column that is at that place, from the left. -1 if there is none.
	void MoveColumn(int iColumn, int iPlace);	//Raises no event.
	void SetGridLines(bool bLines);			//Off at first.
	void SetFullRowSelect(bool bFull);		//On at first. Off: only the first column of a selected row is highlighted.
	void SetRowIcon(int iRow, uint uIcon);	//ICON_*, before the text of the first column.
	void SetRowImage(int iRow, const Image *pImage);	//16 pixels, instead of the icon. Not owned: it has to stay. NULL for the icon.
	void SetRowDim(int iRow, bool bDim);	//Its text is gray, like that of a hidden file.
	void SetRowTag(int iRow, uint uTag);
	uint RowTag(int iRow);					//0 if there is no such row.

	void SetCheckBoxes(bool bCheckBoxes);	//Before the text of the first column.
	void SetRowChecked(int iRow, bool bChecked);	//Raises no event.
	bool RowChecked(int iRow);

	void SetSelectedRow(int iRow);			//-1 for none.
	int SelectedRow(void) { return this->iSelected; }	//With MultiSelect(): the current row.
	void EnsureVisible(int iRow);
	void SetMultiSelect(bool bMulti);
	bool IsSelected(int iRow);
	void SetRowSelected(int iRow, bool bSelected);	//With MultiSelect(). Raises no event, for rows that were sorted again.
	void SetCurrentRow(int iRow);			//The same: no event, and the selection stays.
	int SelectedCount(void);
	void SelectAll(void);
	int DropRow(void) { return this->iDropRow; }	//During DragOver and DragDrop: the row under the mouse, or -1.
	void SelectTag(uint uTag);				//The row with the tag, or none. Does not scroll: for rows that were sorted again.

	void SetSort(int iColumn, bool bDown);	//Only the arrow. -1 for none.
	int SortColumn(void) { return this->iSort; }
	bool SortDown(void) { return this->bSortDown; }

	EventHandler SelectedRowChanged;		//The selection or the current row changed.
	//One click on a row raises RowActivated, a double click does not do so again. Off at first.
	void SetSingleClick(bool bSingle) { this->bSingleClick = bSingle; }

	EventHandler RowActivated;				//A double click on a row, or Enter. A single click with SetSingleClick().
	EventHandler RowCheckChanged;			//The user changed the check box of SelectedRow().
	EventHandler SortClicked;				//SortColumn() and SortDown() are the new ones.
	EventHandler ColumnResized;				//By the user, when the button is released.
	EventHandler ColumnMoved;				//By the user.

protected:
	virtual void OnDescribe(FormDescription *pOut);
	virtual void MenuPosition(int *piX, int *piY);
	virtual void OnPaint(Painter *pPainter);
	virtual uint PointerAt(int iX, int iY);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);
	virtual void OnDragOver(int iX, int iY);
	virtual void OnDragLeave(void);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnDoubleClick(void);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

private:
	typedef struct _tag_List_Column {
		char *sText;
		int iWidth;
		bool bRight;
		bool bUnits;
		int iUnitWidth;						//Of the widest unit, -1 when it has to be measured again.
	} COLUMN;

	typedef struct _tag_List_Row {
		uint uTag;
		bool bDim;
		bool bChecked;
		bool bSelected;						//With MultiSelect().
		bool bBefore;						//It was selected when the button was pressed, for the box.
		uint uIcon;
		const Image *pImage;				//Instead of uIcon.
		char *sCells[LISTVIEW_MAX_COLUMNS];	//NULL is "".
	} ROW;

	ListView(const ListView &);
	ListView &operator=(const ListView &);

	void Layout(void);						//The scroll bars.
	int ColumnLeft(int iColumn);			//In the control, also when it is scrolled away.
	int ColumnsWidth(void);					//All of them together.
	int RowsHeight(void);					//Below the head, without the scroll bar at the bottom.
	int RowsRight(void);					//Where the rows end.
	void PaintGrid(Painter *pPainter);
	void SortBy(int iColumn);				//A click on its head.
	void DragColumn(int iX);
	int VisibleRows(void);
	int UnitWidth(int iColumn);
	int BorderAt(int iX, int iY);			//The column at the left of the line in the head there, -1 if there is none.
	int RowAt(int iY);						//-1 if there is none.
	bool IsOnText(int iRow, int iX);		//The icon or the text of the first column: what can be dragged of a row that is not selected.
	void StartBox(const MOUSEEVENT *pMouse);
	void MoveBox(void);						//To iBoxX and iBoxY.
	void EndBox(void);
	void OnBoxTimer(Component *pSender);
	void Select(int iRow, int iHow);		//SELECT_*: makes it the current row.
	void FreeRow(int iRow);
	void InvalidateRow(int iRow);
	void ToggleCheck(void);					//Of the selected row.
	void PaintCell(Painter *pPainter, int iX, int iY, int iColumn, const char *sText, uint uColor, const ROW *pRow);	//NULL: the head.
	void PaintHead(Painter *pPainter);
	void OnScroll(Component *pSender);

	COLUMN Columns[LISTVIEW_MAX_COLUMNS];
	int iColumns;
	ROW *pRows;
	int iRows;
	int iCapacity;
	int iSelected;
	int iTop;								//The first row that is displayed.
	int iSort;
	bool bSortDown;
	bool bCheckBoxes;
	bool bOnRow;							//The last click was on a row: a double click on the head is none on a row.
	bool bMultiSelect;
	bool bIcons;							//One of the rows has had one.
	int iAnchor;							//Where Shift selects from: the row clicked before.
	bool bClickPending;						//A selected row was pressed: on release only it is selected, if not dragged.
	bool bClickDeselects;					//When Ctrl was down with it.
	bool bSingleClick;						//One click activates a row.
	uint uActivated;						//GetTickCount() of the last one that did.
	SelectionBox Box;						//In all of the rows, the first one is at 0.
	Timer BoxTimer;							//Scrolls while the mouse is above or below the rows.
	int iBoxX;								//The mouse.
	int iBoxY;
	int iDropRow;
	int iHotBorder;							//The line in the head under the mouse, see BorderAt(). -1 for none.
	int iSizing;							//The one that is dragged.
	int iSizingX;
	int iSizingLeft;						//The widths of the columns beside it when that started.
	int iSizingRight;
	ScrollBar Bar;
	ScrollBar BarAcross;
	int iScrollAcross;						//Pixels.
	bool bScrollAcross;
	bool bReorder;
	bool bGridLines;
	bool bFullRow;
	int Order[LISTVIEW_MAX_COLUMNS];		//The column at each place.
	int iPressed;							//The column of the head that the button is down on, -1 for none.
	int iPressedX;
	bool bMoving;							//It is dragged.
	int iMovingX;

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedListView1(void);
	virtual void ReservedListView2(void);
	virtual void ReservedListView3(void);
	virtual void ReservedListView4(void);

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
