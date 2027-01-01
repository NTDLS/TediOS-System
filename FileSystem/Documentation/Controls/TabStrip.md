# TabStrip

`Forms/TabStrip.h`. A row of tabs, one of them selected. It is only the tabs: the form displays what belongs to the selected one. Everything
of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class TabForm : public Form {
public:
	TabForm(void)
	{
		this->SetText("TabStrip");
		this->SetClientSize(300, 160);
		this->Tabs.SetBounds(8, 8, 284, TABSTRIP_HEIGHT);
		this->Tabs.Add("List");
		this->Tabs.Add("Text");
		this->Tabs.SelectedIndexChanged.Add(this, &TabForm::OnTab);
		this->Add(&this->Tabs);

		this->List.SetBounds(8, 8 + TABSTRIP_HEIGHT, 284, 120);
		this->List.Add("Apple");
		this->Add(&this->List);
		this->Editor.SetBounds(8, 8 + TABSTRIP_HEIGHT, 284, 120);
		this->Add(&this->Editor);
		this->OnTab(this);
	}

private:
	void OnTab(Component *pSender)
	{
		this->List.SetVisible(this->Tabs.SelectedIndex() == 0);
		this->Editor.SetVisible(this->Tabs.SelectedIndex() == 1);
	}

	TabStrip Tabs;
	ListBox List;
	TextEditor Editor;
};

extern "C" int ApplicationMain(void)
{
	TabForm Main;
	return Application::Run(&Main);
}
```

For pages with more than one control, put the controls of each page on a [Panel](Panel.md).

## Members

| Member | What it does |
|---|---|
| `int Add(const char *sText)` | Returns its index, -1 without memory. Up to 63 characters |
| `void Remove(int iIndex)` | If it was selected, the one after it is, or the last one. That raises `SelectedIndexChanged` |
| `void SetTabText(int iIndex, const char *sText)`<br>`const char *TabText(int iIndex)` | |
| `void SetCloseButtons(bool bShow)` | The selected tab and the one under the mouse have a "x". `false` by default |
| `int ClosingIndex()` | During `CloseClicked`: which one |
| `void SetTabColor(int iIndex, uint uColor)`<br>`uint TabColor(int iIndex)` | A line in this color at the top of the tab, 0 for none |
| `void SetTabPinned(int iIndex, bool bPinned)`<br>`bool TabPinned(int iIndex)` | A pin instead of the "x", and the middle button does not close it |
| `void Move(int iFrom, int iTo)` | Moves a tab. The selected one stays selected. Raises `TabMoved` |
| `void SetMovable(bool bMovable)` | The user drags tabs to another order with the left button. `false` by default |
| `int MovedFrom()`<br>`int MovedTo()` | During `TabMoved` |
| `void Clear()` | Removes all tabs. The first one that is added after it is selected |
| `int Count()` | How many there are |
| `int TabsWidth()` | Of all tabs together, in pixels |
| `void SetSelectedIndex(int iIndex)`<br>`int SelectedIndex()` | The selected tab |

| Event | When |
|---|---|
| `SelectedIndexChanged` | Another tab was selected, also by `SetSelectedIndex()` |
| `TabMoved` | A tab went to another place, by the user or `Move()` |
| `CloseClicked` | The "x" of a tab was clicked, or the tab with the middle button. The form decides: `Remove(ClosingIndex())` |

When there is no room for all tabs, there are two arrows at the right, and the wheel moves the tabs too. A right click also selects the tab, before the menu.

Left and Right select another tab while it has the focus. `TABSTRIP_HEIGHT` is 24 pixels. A text has at most `TABSTRIP_TEXT_SIZE` (64) characters, with the zero at the end.

## From Control

`TabStrip` is a [Control](Control.md), so it also has these. The links say what they do.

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
| `const char *TypeName()` | `"TabStrip"`, for the form [as text](../Forms/FormDescription.md) |
