# Form

`Forms/Form.h`. What an application displays on the desktop, with a title bar and a frame. It is a [Control](../Controls/Control.md), so everything there
works on it too: `SetText()` is the title, and `Add()` puts controls on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class NotesForm : public Form {
public:
	NotesForm(void)
	{
		this->bChanged = false;
		this->SetText("Notes");
		this->SetClientSize(360, 220);
		this->SetMinimumSize(240, 160);

		this->Note.SetBounds(12, 12, 336, 24);
		this->Note.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT);
		this->Note.TextChanged.Add(this, &NotesForm::OnChanged);
		this->Add(&this->Note);

		this->CloseButton.SetText("Close");
		this->CloseButton.SetLocation(260, 182);
		this->CloseButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->CloseButton.Click.Add(this, &NotesForm::OnClose);
		this->Add(&this->CloseButton);
		this->SetCancelButton(&this->CloseButton);
	}

protected:
	//Asked by Close(), the button in the title bar and Alt+F4.
	virtual bool OnClosing(void)
	{
		return !this->bChanged
			|| MessageBox::Show(this, "Close without saving?", "Notes", MB_YESNO, ICON_QUESTION) == DIALOG_YES;
	}

	//A key that no control used.
	virtual bool OnKeyDown(const KEYPRESS *pKey)
	{
		if(pKey->uKey == KEY_F1)
		{
			MessageBox::Show(this, "Type a note.", "Help", MB_OK, ICON_INFORMATION);
			return true;
		}
		return Form::OnKeyDown(pKey);
	}

private:
	void OnChanged(Component *pSender) { this->bChanged = true; }
	void OnClose(Component *pSender) { this->Close(); }

	TextBox Note;
	Button CloseButton;
	bool bChanged;
};

extern "C" int ApplicationMain(void)
{
	NotesForm Main;
	return Application::Run(&Main);
}
```

## Before Show()

Set these in the constructor. They are used when the form is opened.

| Member | What it does | Default |
|---|---|---|
| `void SetBorderStyle(uint uBorder)`<br>`uint BorderStyle()` | The frame, see below | `FORMBORDER_SIZABLE` |
| `void SetCanMinimize(bool bCan)` | The button to minimize | `true` |
| `void SetCanMaximize(bool bCan)` | The button to maximize, and a double click on the title | `true` |
| `void SetCanClose(bool bCan)` | The button to close, and Alt+F4. `Close()` still works | `true` |
| `void SetShowInTaskbar(bool bShow)` | A button on the taskbar. Dialogs use `false` | `true` |
| `void SetLayer(uint uLayer)`<br>`uint Layer()` | 0, or `FORM_BOTTOM` (below all others, like the background of Desktop) or `FORM_TOPMOST` (above all others, like a menu). Also while it is open | 0 |
| `void SetCanActivate(bool bCan)` | `false`: a click leaves the keys where they are, like the taskbar does | `true` |
| `void SetMinimumSize(int iWidth, int iHeight)` | The user can not make it smaller, and neither can `SetBounds()`. Includes the frame | Room for the title bar |
| `void SetIcon(const Image *pIcon)`<br>`const Image *Icon()` | The [picture](../Libraries/Imaging.md) at the left of the title and on the taskbar. It also works later. The form does not own it: it has to stay, like that of a [resource](../Guide/Resources.md) | That of the application, `NULL` for a form that is not on the taskbar |
| `void SetShowIcon(bool bShow)` | `false`: only the taskbar has the icon | `true` |

An icon has `FORM_ICON_SIZE` (16) pixels, and others are drawn in that size. A form with `SetShowInTaskbar(false)`, like a dialog, only has an icon that it gets with `SetIcon()`.

| Border | Value | Meaning |
|---|---|---|
| `FORMBORDER_NONE` | 0 | No frame and no title bar, like a menu |
| `FORMBORDER_FIXED` | 1 | Can not be resized |
| `FORMBORDER_SIZABLE` | 2 | Can be resized by its frame and corners |

`SetBorderStyle()` comes before `SetClientSize()`, which adds the size of the frame. It also works while the form is open, like for a full screen:
`SetBorderStyle(FORMBORDER_NONE)` and `SetBounds()` of the whole screen. `SetLayer()` does too.

## Size and place

| Member | What it does |
|---|---|
| `void SetClientSize(int iWidth, int iHeight)` | The size of the inside. Usually the best one to use |
| `void SetSize(int iWidth, int iHeight)` | The size with the frame. `Show()` still picks the place |
| `SetBounds()`, `SetLocation()` | Also the place, on the desktop |
| `void CenterToScreen()` | Puts it in the middle |
| `Rect ClientRect()` | The inside of the frame, as a [Rect](Painter.md#rect). Positions of controls are relative to its corner |
| `Rect ContentRect()` | The client area without the menu bar and the status bar, with its corner relative to the client area |

Without a place, forms are put a little further to the right and below for each form that is open. A dialog goes over its owner.

## Display and close

| Member | What it does |
|---|---|
| `bool Show()` | Opens it, or activates it if it is open. `false` if no form could be made |
| `int ShowDialog(Form *pOwner)` | Opens it over its owner and waits until it is closed, see [Dialogs](Dialogs.md) |
| `void SetDialogResult(int iResult)`<br>`int DialogResult()` | What `ShowDialog()` returns. Setting it closes the form |
| `void Close()` | Closes it, unless `OnClosing()` returns `false`. The object stays, and `Show()` opens it again with everything in it |
| `bool IsOpen()` | It has a form, also when it is minimized |
| `bool IsBusy()` | A dialog or a menu of it is open, or something is dragged. A timer should not change what is displayed then |
| `void Activate()`<br>`bool IsActive()` | To the top, with the keys |
| `void Minimize()`<br>`void Maximize()`<br>`void Restore()` | Its state |
| `void Hide()`<br>`bool IsHidden()` | Takes an open form off the screen and the taskbar without closing it. `Show()` displays it again, as it was |
| `uint FormState()` | `FORMSTATE_HIDDEN` (0), `FORMSTATE_NORMAL` (1), `FORMSTATE_MINIMIZED` (2), `FORMSTATE_MAXIMIZED` (3), or a side of `Dock()` |
| `void Dock(uint uState)` | A part of the desktop: `FORMSTATE_LEFT`, `FORMSTATE_RIGHT`, `FORMSTATE_TOPLEFT`, `FORMSTATE_TOPRIGHT`, `FORMSTATE_BOTTOMLEFT` or `FORMSTATE_BOTTOMRIGHT` |
| `bool CanDock()` | Its size can be changed, and it can be maximized |
| `bool SetTrayIcon(const Image *pIcon, const char *sText)` | An icon of 16 pixels beside the clock, with a text that is displayed when the mouse is over it. It stays while the form is hidden or minimized, until `NULL` removes it or the form is closed. Calling it again changes both. `false` for a form that is not open |
| `int TrayX()`<br>`int TrayY()` | During the events of that icon: where on the screen |

Only an open form can be minimized, maximized and docked: do it after `Show()`. The user [docks](../Guide/Desktop.md#docking) a form by dragging its title to an edge of the screen.

## Menu bar and status bar

| Member | What it does |
|---|---|
| `void SetMainMenu(MainMenu *pMenu)` | Puts a [MainMenu](../Controls/Menu.md) at the top, and gives it the keys Alt, F10 and its shortcuts |
| `void SetStatusBar(StatusBar *pBar)` | Puts a [StatusBar](../Controls/StatusBar.md) at the bottom |

Both stay there when the form is resized. The form does not own them: make them members. Call these before using `ContentRect()`.

## Events

| Event | When |
|---|---|
| `Closed` | The form was closed |
| `Activated`, `Deactivated` | It got or lost the keys |
| `FilesDropped` | [Files](DragAndDrop.md#dropping-files-on-a-form) of any application were dropped on the form. `DragFiles()` has their paths |
| `TrayClick`, `TrayDoubleClick` | The icon of `SetTrayIcon()` was clicked. A double click raises `TrayClick` first |
| `TrayMenu` | It was clicked with the right button: display a [ContextMenu](../Controls/Menu.md) with `Menu.Show(this, TrayX() - Left(), TrayY() - Top())` |
| `Resize`, `TextChanged`, ... | Those of [Control](../Controls/Control.md#events) |

There is no event for the first `Show()`. Do it in the constructor, or in a public function that `ApplicationMain()` calls.

## To override

| Function | What it is for |
|---|---|
| `bool OnClosing()` | Return `false` to stay open. Also called when the system shuts down, which terminates the process 15 seconds later. Not asked for the main form when Ctrl+C or `Application::Exit()` terminates the process |
| `void OnClosed()` | Raises `Closed` |
| `bool OnPreviewKey(const KEYPRESS *pKey)` | A key, before the control with the focus and the menus get it. Return `true` to keep it from them. For keys that need another one before them, like Ctrl+K, Ctrl+C |
| `bool OnKeyDown(const KEYPRESS *pKey)` | Keys that no control used. Return `true` if you did |
| `void OnPaint(Painter *pPainter)` | Fills the client area and draws the frame. Call `Form::OnPaint()` first, then draw. Positions are in the form, so add `ClientRect().iX` and `iY` |
| `void OnResize()` | Place controls that anchors can not handle. Call `Form::OnResize()` as well |
| `void OnTextChanged()` | Also changes the title of the form |
| `void OnDesktopChanged(uint uForm)` | Only for the owner of the desktop, like a taskbar: a form was created, closed, activated, or changed its title or state |
| `void OnSystemKey(const KEYPRESS *pKey)` | Only for the owner of the desktop: a key that is not for the active form, like Alt+Tab. See `FORMEVENT_SYSTEMKEY` in [Desktop and forms](../API/Desktop.md#formevent) |
| `void OnScreenSize()` | The desktop has another size. `Form::OnScreenSize()` moves the form back onto the screen, makes it smaller if it has to, and gives a maximized one the new work area |
| `void OnPowerChanged()` | The battery, the lid or the brightness changed: [`PowerStatus::GetInfo()`](../API/PowerStatus.md) tells what they are now |
| `void OnConsoleChanged(uint uProcessId)` | A console that the application hosts changed. Give it to [ConsoleView::ConsoleChanged()](../Controls/ConsoleView.md) |
| `const char *TypeName()` | `"Form"`, for the form [as text](FormDescription.md) |

`void SetMouseOwner(Control *pControl)` gives one control everything that the mouse does, wherever the pointer is: for `Mouse::Capture()`, which hides it. `NULL` ends that.

`void SetBusy(bool bBusy)` shows the hourglass over the client area, for something that takes long. It shows at once, also while the form does not read events:

```cpp
this->SetBusy(true);
this->Import();
this->SetBusy(false);
```

`DoDragDrop()`, `DoDragFiles()`, `DragFiles()`, `SetDragText()`, `DragSource()`, `DragButton()`, `DragX()`, `DragY()`, `DragModifiers()`, `SetDragEffect()` and `DragEffect()` are in
[Drag and drop](DragAndDrop.md).

## Keys

A key goes to the first of these that uses it:

1. While something is dragged: Escape stops the drag, and all other keys are ignored.
2. The form, `OnPreviewKey()`.
3. Alt+F4: closes the form, if it can be closed.
4. The control with the focus, for its own keys that a menu item can have too: Ctrl+C in a [TextBox](../Controls/TextBox.md). See `TakesKey()` of [Control](../Controls/Control.md).
5. The menu bar: Alt with a letter, F10, and the shortcuts of its items.
6. The control with the focus, `OnKeyDown()`.
7. Tab and Shift+Tab: the next or previous tab stop, in the order the controls were added.
8. Shift+F10: the menu for a right click on the control with the focus, or on what it is in.
9. The form, `OnKeyDown()`.
10. Alt with a letter: the [Button](../Controls/Button.md) with that `&` letter.
11. Enter: the `AcceptButton`. Escape: the `CancelButton`.

| Member | What it does |
|---|---|
| `void SetAcceptButton(Control *pButton)` | Enter clicks it |
| `void SetCancelButton(Control *pButton)` | Escape clicks it |

Ctrl+C is a key like the others, unless `Application::SetExitOnCtrlC(true)` was called. `Show()` gives the focus to the first tab stop, if no
control has it yet: call `Focus()` in the constructor, after `Add()`, for another one.

## Mouse

- The title bar moves the form, the frame and corners resize it, and a double click on the title maximizes it. A [status bar](../Controls/StatusBar.md) has a size grip in the corner of a form that can be resized.
- The control that a button is pressed on gets the mouse until all buttons are released. The left and the right button also give it the focus, if it can have it.
- A release of the left button over that control is a `Click`. A release of the right button displays its context menu, or the one of the
  nearest parent that has one.

## From Control

`Form` is a [Control](../Controls/Control.md), so it also has these. The links say what they do.

| For | Members |
|---|---|
| [Text](../Controls/Control.md#state) | `SetText(sText)`, `Text()` |
| [Position and size](../Controls/Control.md#position-and-size) | `SetBounds(iX, iY, iWidth, iHeight)`, `Bounds()`, `SetLocation(iX, iY)`, `Left()`, `Top()`, `SetSize(iWidth, iHeight)`, `Width()`, `Height()`, `SetAnchor(uAnchor)`, `Anchor()`, `ClientRect()`, `ClientWidth()`, `ClientHeight()`, `FormX()`, `FormY()` |
| [Displayed and enabled](../Controls/Control.md#state) | `SetVisible(bVisible)`, `Visible()`, `IsShown()`, `SetEnabled(bEnabled)`, `Enabled()` |
| [Colors](../Controls/Control.md#state) | `SetBackColor(uColor)`, `BackColor()`, `SetForeColor(uColor)`, `ForeColor()` |
| [Anything of the application](../Controls/Control.md#state) | `SetTag(pTag)`, `Tag()` |
| [Focus](../Controls/Control.md#focus-and-input) | `SetTabStop(bTabStop)`, `TabStop()`, `CanFocus()`, `Focus()`, `Focused()` |
| [Clicks and the mouse](../Controls/Control.md#focus-and-input) | `PerformClick()`, `SetContextMenu(pMenu)`, `GetContextMenu()`, `SetMouseThrough(bThrough)`, `MouseThrough()` |
| [Drag and drop](../Controls/Control.md#focus-and-input) | `SetAllowDrop(bAllow)`, `AllowDrop()`, `SetAllowDropFiles(bAllow)`, `AllowDropFiles()` |
| [Parent and children](../Controls/Control.md#parent-and-children) | `Add(pChild)`, `Remove(pChild)`, `Parent()`, `FindForm()` |
| [Drawing it again](../Controls/Control.md#drawing) | `Invalidate()`, `Invalidate(rArea)` |
| [Events](../Controls/Control.md#events) | `Click`, `DoubleClick`, `TextChanged`, `Resize`, `GotFocus`, `LostFocus`, `ItemDrag`, `DragOver`, `DragLeave`, `DragDrop` |

## Defaults

400 x 300 pixels with the frame, `COLOR_FACE`, sizable, with all three buttons.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `FORM_TITLE_HEIGHT` | `Form.h` | 24 | The height of the title bar |
| `FORM_DIRTY_AREAS` | `Form.h` | 8 | Rectangles that are remembered to draw |
| `TITLE_BUTTON_WIDTH` | `Form.cpp` | 34 | The width of each button in the title bar |
| `SIZABLE_BORDER` | `Form.cpp` | 4 | The width of the frame of a sizable form. A fixed one has 1 |
| `CORNER_SIZE` | `Form.cpp` | 16 | How close to a corner the frame resizes in both directions |
| `DRAG_DISTANCE` | `Form.cpp` | 5 | Pixels that the mouse moves with a button down before it drags an item |
| `HIT_NONE`, `HIT_CLIENT`, `HIT_CAPTION`, `HIT_MINIMIZE`, `HIT_MAXIMIZE`, `HIT_CLOSE`, `HIT_FRAME` | `Form.cpp` | 0 to 6 | Which part of the form is under the mouse |
| `HIT_RESIZE` | `Form.cpp` | 0x100 | Added to the sides that are resized |
| `MOUSE_DOWN`, `MOUSE_UP`, `MOUSE_MOVE`, `MOUSE_WHEEL` | `Form.cpp` | 1 to 4 | Which `OnMouse...()` function is called |
