# PathBar

`Forms/PathBar.h`. A path, as in the Explorer of Windows 7: each directory in it can be clicked. A click at the right of them turns it into a
text box, which completes what is typed. Everything of [Control](Control.md) works on it. Since 1.2.

## Example

```cpp
#include "Common/Forms/Forms.h"

class PathForm : public Form {
public:
	PathForm(void)
	{
		this->SetText("PathBar");
		this->SetClientSize(400, 200);
		this->Location.SetBounds(8, 8, 384, 24);
		this->Location.SetPath("C:\\System\\Fonts");
		this->Location.Chosen.Add(this, &PathForm::OnChosen);
		this->Add(&this->Location);
	}

private:
	void OnChosen(Component *pSender)
	{
		SYSFILEINFO Info;
		const char *sTarget = this->Location.Target();
		if(FileSystem::GetFileInfo(sTarget, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY))
		{
			this->Location.AddRecent(sTarget);
			this->Location.SetPath(sTarget);
			this->Location.EndEdit();
		}
	}

	PathBar Location;
};

extern "C" int ApplicationMain(void)
{
	PathForm Main;
	return Application::Run(&Main);
}
```

## Input

| Input | What it does |
|---|---|
| A click on a directory | `Chosen`, with the path up to it |
| A click on `<<` | A menu of the first directories of a path that does not fit |
| A click at the right of the path | The text box, with the path selected |
| Typing | A list of the recent paths that start like that, and of the directories. Not those of a drive of a Remote Desktop client |
| Up, Down | Choose one in the list |
| Tab | Completes the path, and lists the directories in it |
| Enter, a click in the list | `Chosen`, with what is in the text box |
| Esc | Closes the list, and then ends the typing |

The typing also ends when another control gets the focus.

## Members

| Member | What it does |
|---|---|
| `PathBar()` | Empty, 300 by 24 pixels |
| `void SetPath(const char *sPath)` | A complete path, like `C:\Files`. While the user types, the text stays |
| `const char *Path()` | The one that was set |
| `const char *Target()` | What `Chosen` asks for. From a click it is a complete path, from the keys what was typed: it can be relative, or in quotes, or not be there |
| `void Edit()` | The text box, with the path selected, and the focus |
| `void EndEdit()` | The directories again |
| `bool Editing()` | The text box is displayed |
| `void SetShowHidden(bool bShow)` | Hidden directories are listed while typing |
| `void AddRecent(const char *sPath)` | The first one of the recent paths now. It keeps `PATHBAR_RECENT` (20) of them |
| `void ClearRecent(void)` | Forgets them |
| `int RecentCount()` | How many there are |
| `const char *Recent(int iIndex)` | The newest is 0, `""` if there is no such one. To keep them after the application ends, save and add them |

| Event | When |
|---|---|
| `Chosen` | The user asked for a path. The application goes there, or says why it can not, and calls `EndEdit()` |
| `Cancelled` | The user ended the typing with Esc: a place to give the focus to another control |

A path has room for `PATHBAR_MAX_PATH` (512) characters and `PATHBAR_MAX_PARTS` (64) directories.

## From Control

`PathBar` is a [Control](Control.md), so it also has these. The links say what they do.

| For | Members |
|---|---|
| [Text, not displayed by this control](Control.md#state) | `SetText(sText)`, `Text()`. The path is `Path()` |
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
| `const char *TypeName()` | `"PathBar"`, for the form [as text](../Forms/FormDescription.md) |
