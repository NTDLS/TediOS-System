# TreeView and TreeNode

`Forms/TreeView.h`. Items in a tree, which open and close to display the items below them. The tree owns its nodes: they are made with
`Add()` and never with `new`. Everything of [Control](Control.md) works on the `TreeView`.

## Example

Directories that are only read when they are opened:

```cpp
#include "Common/Forms/Forms.h"
#include "Common/STDLib.H"

class TreeForm : public Form {
public:
	TreeForm(void)
	{
		this->SetText("TreeView");
		this->SetClientSize(300, 300);

		this->Tree.SetBounds(12, 12, 276, 250);
		this->Tree.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Tree.BeforeExpand.Add(this, &TreeForm::OnExpand);
		this->Tree.AfterSelect.Add(this, &TreeForm::OnSelect);
		this->Add(&this->Tree);

		this->Path.SetLocation(12, 272);
		this->Path.SetAnchor(ANCHOR_LEFT | ANCHOR_BOTTOM);
		this->Add(&this->Path);

		TreeNode *pDisk = this->Tree.Add("C:", NULL, ICON_DISK);
		pDisk->SetHasChildren(true);		//Displays the "+", OnExpand() fills it.
		this->Tree.SetSelectedNode(pDisk);
	}

private:
	//The path of a node, from the texts of its parents.
	void GetPath(TreeNode *pNode, char *sPath)
	{
		if(pNode->Parent())
		{
			this->GetPath(pNode->Parent(), sPath);
			strcat(sPath, "\\");
		}
		else{
			*sPath = 0;
		}
		strcat(sPath, pNode->Text());
	}

	void OnExpand(Component *pSender)
	{
		TreeNode *pNode = this->Tree.ExpandingNode();
		if(pNode->FirstChild())
		{
			return;		//It was read before.
		}
		char sDirectory[APPLICATION_MAX_PATH];
		this->GetPath(pNode, sDirectory);
		strcat(sDirectory, "\\");

		SYSFILEINFO Info[16];
		uint uPosition = 0;
		uint uCount;
		while((uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, Info, 16)) != 0 && uCount != FILE_ERROR)
		{
			for(uint uFile = 0; uFile < uCount; uFile++)
			{
				if(Info[uFile].uAttributes & FILEATTRIB_DIRECTORY)
				{
					pNode->Add(Info[uFile].sName, NULL, ICON_DIRECTORY)->SetHasChildren(true);
				}
			}
		}
		if(!pNode->FirstChild())
		{
			pNode->SetHasChildren(false);	//No directories in it: the "+" goes away.
		}
	}

	void OnSelect(Component *pSender)
	{
		char sPath[APPLICATION_MAX_PATH] = "";
		if(this->Tree.SelectedNode())
		{
			this->GetPath(this->Tree.SelectedNode(), sPath);
		}
		this->Path.SetText(sPath);
	}

	TreeView Tree;
	Label Path;
};

extern "C" int ApplicationMain(void)
{
	TreeForm Main;
	return Application::Run(&Main);
}
```

## TreeNode

| Member | What it does |
|---|---|
| `TreeNode *Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE)` | Adds a child at the end, and returns it |
| `TreeNode *Insert(TreeNode *pBefore, const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE)` | The same, but before that child. `NULL` for the end |
| `void Remove(TreeNode *pChild)`<br>`void Clear()` | Deletes one child, or all, with everything below them |
| `void SetText(const char *sText)`<br>`const char *Text()` | The text |
| `void SetTag(void *pTag)`<br>`void *Tag()` | Any pointer, for the application |
| `void SetIcon(uint uIcon)` | An `ICON_*` of [Painter](../Forms/Painter.md#icons) |
| `void SetImage(const Image *pImage)` | A picture of 16 pixels instead of the icon. The node does not own it, so it has to stay. `NULL` for the icon |
| `void SetBold(bool bBold)` | Its text is bold, for one that is different from the others |
| `void SetDim(bool bDim)` | Its text is gray, like that of a hidden file |
| `void SetHasChildren(bool bHas)` | Displays the `+` before there are children. They are then added in `BeforeExpand` |
| `bool HasChildren()` | It has children, or `SetHasChildren(true)` says so |
| `TreeNode *Parent()` | The node that it is in, `NULL` at the top |
| `TreeNode *FirstChild()`<br>`TreeNode *Next()` | Walks over the children: `for(TreeNode *p = pNode->FirstChild(); p; p = p->Next())` |
| `int Level()` | How deep it is, 0 at the top |
| `bool Selected()` | It is selected. Works in both modes |
| `bool Expanded()`<br>`void Expand()`<br>`void Collapse()`<br>`void Toggle()` | Opens and closes it |

## TreeView

| Member | What it does |
|---|---|
| `TreeNode *Add(const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE)` | Adds a node at the top level, and returns it |
| `TreeNode *Insert(TreeNode *pBefore, const char *sText, void *pTag = NULL, uint uIcon = ICON_NONE)` | The same, but before that node. `NULL` for the end |
| `void Remove(TreeNode *pNode)` | Deletes a node, also one at the top, with everything below it |
| `void Clear()` | Deletes every node |
| `TreeNode *FirstNode()` | The first node at the top, `NULL` if there is none |
| `void SetSelectedNode(TreeNode *pNode)`<br>`TreeNode *SelectedNode()` | Selects only this one, and opens its parents. `NULL` for none |
| `void EnsureVisible(TreeNode *pNode)` | Scrolls so that it can be seen |
| `int TopRow()`<br>`void SetTopRow(int iRow)` | The first row that is displayed. For scrolling back to the same place after the nodes were made again |
| `TreeNode *ExpandingNode()` | During `BeforeExpand`: the node that opens |
| `TreeNode *DropNode()` | During `DragOver` and `DragDrop`: the node under the mouse, or `NULL` |
| `void SetShowLines(bool bLines)` | Dotted lines from each node to its parent and the nodes beside it, also at the top. Off at first |
| `void SetMultiSelect(bool bMulti)`<br>`bool MultiSelect()` | More than one node can be selected. `SelectedNode()` is then the current node |
| `void SetNodeSelected(TreeNode *pNode, bool bSelected)` | Selects or unselects one, the others stay |
| `int SelectedCount()` | How many are selected |
| `TreeNode *NextSelected(TreeNode *pAfter)` | The next selected node in the order of the tree, the first one after `NULL` |
| `void SelectAll()`<br>`void ClearSelection()` | All rows that are displayed, or none |

```cpp
for(TreeNode *pNode = this->Tree.NextSelected(NULL); pNode; pNode = this->Tree.NextSelected(pNode))
{
	printf("%s\n", pNode->Text());
}
```

## Events

| Event | When |
|---|---|
| `AfterSelect` | `SelectedNode()` or the selection changed |
| `BeforeExpand` | `ExpandingNode()` opens: the time to add its children |
| `NodeActivated` | Enter, or a double click on a node |

## Keys and mouse

| Input | What it does |
|---|---|
| Up, Down, Page Up, Page Down, Home, End | Moves the selection |
| Right | Opens the node, or goes to its first child when it is open |
| Left | Closes the node, or goes to its parent when it is closed |
| A letter | The next row that starts with it, after the current one, and from the top after the last. Closed nodes are not searched |
| Enter | Raises `NodeActivated`. If that has no handler, the key goes to the form |
| A click on the `+` or `-` | Opens or closes it |
| A double click on a node | Raises `NodeActivated`. If that has no handler, it opens or closes the node |
| The wheel | Scrolls |
| Ctrl+click, Shift+click, Shift with the arrows, Ctrl+A, Ctrl+Space | As in a [ListBox](ListBox.md), with `SetMultiSelect(true)` |

Closing a node unselects the nodes in it.

## From Control

`TreeView` is a [Control](Control.md), so it also has these. The links say what they do.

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

200 x 200 pixels, a tab stop, `COLOR_CONTENT`, rows of `UI_ROW_HEIGHT` (18).

## Constants

Private, in `TreeView.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `INDENT` | 16 | How far each level is to the right of the one above it |
| `GLYPH_WIDTH` | 16 | The room for the `+` or `-` |
| `ICON_GAP` | 4 | Pixels between the icon and the text |
| `TREESELECT_*` | | How `Select()` changes the selection, the same as the `SELECT_*` of [ListBox](ListBox.md#constants) |
| `const char *TypeName()` | `"TreeView"`, for the form [as text](../Forms/FormDescription.md) |
