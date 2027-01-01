# ToolBar

`Forms/ToolBar.h`. A row of buttons with small pictures, which can have a text too, under the menu bar. Everything of [Control](Control.md) also works.

```cpp
MainForm::MainForm(void)
{
	this->SetMainMenu(&this->Menu);
	this->SetStatusBar(&this->Status);

	this->Tools.Add(Resources::Open.GetImage(), "Open file (Ctrl+O)", this, &MainForm::OnOpen);
	this->pSaveButton = this->Tools.Add(Resources::Save.GetImage(), "Save (Ctrl+S)", this, &MainForm::OnSave);
	this->Tools.AddSeparator();
	this->Tools.Add(Resources::Undo.GetImage(), "Undo (Ctrl+Z)", this, &MainForm::OnUndo);
	this->Tools.HintChanged.Add(this, &MainForm::OnHint);
	this->Add(&this->Tools);

	this->pSaveButton->SetEnabled(false);
}

void MainForm::OnResize(void)
{
	Form::OnResize();
	const Rect rContent = this->ContentRect();
	this->Tools.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, TOOLBAR_DEFAULT_HEIGHT);
}

void MainForm::OnHint(Component *pSender)
{
	this->Status.SetText(this->Tools.Hint());
}
```

The pictures are [resources](../Guide/Resources.md) of the application. A [form](../Guide/Forms.md#menus-and-bars) that is made with the designer has the whole bar in its `.form` file, with the icons, and needs none of this.

## Members

| Member | What it does |
|---|---|
| `template <class TObject> ToolBarButton *Add(const Image *pImage, const char *sHint, TObject *pObject, void (TObject::*pMethod)(Component *))` | Adds a button, and returns its `ToolBarButton`, which the bar owns. The picture has 16 x 16 pixels. The bar does not own that: it has to stay, like that of a [resource](../Guide/Resources.md) |
| `ToolBarButton *Add(const Image *pImage, const char *sHint)` | The same without a handler: `pButton->Click.Add(this, &MyForm::OnSave)` adds one |
| `void AddSeparator()` | A line between two groups |
| `const char *Hint()` | What the button under the mouse does, `""` if there is none. It is also displayed in a box below the button, when the mouse rests on it |
| `Rect PartArea(int iIndex)` | Where a button or a separator is, in the bar. They count from 0, in the order in which they were added. Empty if there are not that many, or it is not displayed |

| Member of `ToolBarButton` | What it does |
|---|---|
| `void SetEnabled(bool bEnabled)`<br>`bool Enabled()` | A disabled button is pale, and can not be clicked |
| `void SetVisible(bool bVisible)`<br>`bool Visible()` | An invisible one takes no room. A separator is only displayed between two buttons that are |
| `void SetText(const char *sText)` | A text at the right of the picture, `""` for none. When they do not all fit, the bar displays only the pictures |
| `void SetHint(const char *sHint)` | Another hint than the one that `Add()` got |
| `void SetDropDown(bool bDropDown)` | A small arrow at the right, for a button that opens a menu. Without a picture and a text, only the arrow is displayed |
| `void SetChecked(bool bChecked)`<br>`bool Checked()` | Displayed as pressed, for something that is on. A click does not change it. Since 1.4 |
| `Rect Area()` | Where it is, in the bar. Empty when it is not visible |

| Event | When |
|---|---|
| `Click`, of a button | It was clicked |
| `HintChanged` | The mouse is over another button, or over none |

The bar never gets the focus, so the editor keeps it when a button is clicked. `TOOLBAR_DEFAULT_HEIGHT` is 28 pixels.

A button that opens a menu shows it below itself. `WasJustClosed()` lets a second click close it:

```cpp
void MainForm::OnViewButton(Component *pSender)
{
	if(!this->ViewDrop.WasJustClosed())
	{
		this->ViewDrop.Show(&this->Tools, this->pViewButton->Area().iX, this->pViewButton->Area().Bottom());
	}
}
```

## From Control

`ToolBar` is a [Control](Control.md), so it also has these. The links say what they do.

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
| [Parent and children](Control.md#parent-and-children) | `Remove(pChild)`, `Parent()`, `FindForm()` |
| [Drawing it again](Control.md#drawing) | `Invalidate()`, `Invalidate(rArea)` |
| [Events](Control.md#events) | `Click`, `DoubleClick`, `TextChanged`, `Resize`, `GotFocus`, `LostFocus`, `ItemDrag`, `DragOver`, `DragLeave`, `DragDrop` |
| `const char *TypeName()` | `"ToolBar"`, for the form [as text](../Forms/FormDescription.md) |
