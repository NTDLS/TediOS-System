# Control

`Forms/Control.h`. The base class of everything on a form, and of [Form](../Forms/Form.md) itself. Every member on this page works on
every control in this directory.

A control is usually a member of the form class. The constructor of the form sets it up and adds it:

```cpp
MainForm::MainForm(void)
{
	this->SetText("Hello");
	this->OkButton.SetText("OK");
	this->OkButton.SetBounds(10, 10, 80, 26);
	this->OkButton.SetAnchor(ANCHOR_RIGHT | ANCHOR_BOTTOM);
	this->OkButton.Click.Add(this, &MainForm::OnOk);
	this->Add(&this->OkButton);
}
```

A parent does not own its children. A control that is a member is destroyed with the form. One made with `new` has to be deleted by
the application. A control leaves its parent when it is destroyed.

## Parent and children

| Member | What it does |
|---|---|
| `void Add(Control *pChild)` | Puts a control on this one. If it was on another one, it leaves that. Children are drawn in the order they were added: the last one is on top. A `Form` can not be added |
| `void Remove(Control *pChild)` | Takes it off again. It is not deleted |
| `Control *Parent()` | The control that it is on, or `NULL` |
| `Form *FindForm()` | The form that it is on, at any depth, or `NULL` |

## Position and size

All in pixels, relative to the client area of the parent. For a form they are on the desktop.

| Member | What it does |
|---|---|
| `void SetBounds(int iX, int iY, int iWidth, int iHeight)` | Position and size |
| `void SetLocation(int iX, int iY)`<br>`void SetSize(int iWidth, int iHeight)` | Only one of them |
| `Rect Bounds()` | All four as a [Rect](../Forms/Painter.md#rect) |
| `int Left()`<br>`int Top()`<br>`int Width()`<br>`int Height()` | One by one |
| `void SetAnchor(uint uAnchor)`<br>`uint Anchor()` | The sides that keep their distance when the parent changes size. See [Layout](../Forms/Layout.md) |
| `Rect ClientRect()` | Where its children are. All of the control, unless it has a border or a frame |
| `int ClientWidth()`<br>`int ClientHeight()` | The size of `ClientRect()` |
| `int FormX()`<br>`int FormY()` | Where it is in its form |

| Anchor | The side that it keeps its distance to |
|---|---|
| `ANCHOR_LEFT` (0x0001) | Left |
| `ANCHOR_TOP` (0x0002) | Top |
| `ANCHOR_RIGHT` (0x0004) | Right. Together with left: it gets wider with the parent |
| `ANCHOR_BOTTOM` (0x0008) | Bottom. Together with top: it gets higher with the parent |

## State

| Member | What it does |
|---|---|
| `void SetText(const char *sText)`<br>`const char *Text()` | The text: the title of a form, the label of a button, what is in a text box. It is copied. `Text()` is never `NULL` |
| `void SetVisible(bool bVisible)`<br>`bool Visible()` | Hides or displays it, with its children |
| `bool IsShown()` | It and all of its parents are visible |
| `void SetEnabled(bool bEnabled)` | A disabled control gets no keys and no mouse, and is drawn gray. So are its children |
| `void SetPointer(uint uShape)` | What the mouse pointer looks like over it, a [`POINTER_*`](../API/Mouse.md#pointer-shapes). `POINTER_ARROW` unless set |
| `bool Enabled()` | It and all of its parents are enabled |
| `void SetBackColor(uint uColor)`<br>`uint BackColor()` | `0x00RRGGBB`, like `RGB(255, 255, 255)` or a name of [Theme.h](../Forms/Painter.md#colors) |
| `void SetForeColor(uint uColor)`<br>`uint ForeColor()` | The color of the text |
| `void SetTag(void *pTag)`<br>`void *Tag()` | Any pointer, for the application |
| `const char *TypeName()` | The name of the class, for the form [as text](../Forms/FormDescription.md). Override it in a control of your own |

`COLOR_PARENT` (0xFF000000) as a color means: the color of the parent. It is the default of most controls. Without a parent it is
`COLOR_FACE` behind and `COLOR_TEXT` in front.

## Focus and input

| Member | What it does |
|---|---|
| `void SetTabStop(bool bTabStop)`<br>`bool TabStop()` | It can have the focus, and Tab stops at it |
| `bool CanFocus()` | It is a tab stop that is displayed and enabled |
| `bool Focus()` | Gives it the keys. `false` if it can not have them |
| `bool Focused()` | It has the focus of its form |
| `bool HasFocus()` | The same, also for a control in it |
| `bool HasMouse()` | The mouse is over it, or over a control in it |
| `void SetContextMenu(ContextMenu *pMenu)`<br>`ContextMenu *GetContextMenu()` | The [ContextMenu](Menu.md) for a right click, and for Shift+F10 |
| `void PerformClick()` | Does what a click does. Nothing if it is disabled |
| `void SetMouseThrough(bool bThrough)`<br>`bool MouseThrough()` | The mouse goes to what is under the control, as if it was not there. For a tip |
| `void SetPreview(bool bPreview)`<br>`bool Preview()` | The controls on it are only displayed: they do not get the mouse, keys or the focus, and look as always. For an application that displays a form which is not at work, like the designer of [Visual Dev](../Guide/VisualDev.md) |
| `void SetAllowDrop(bool bAllow)`<br>`bool AllowDrop()` | Things of the same form can be dropped on it. See [Drag and drop](../Forms/DragAndDrop.md) |
| `void SetAllowDropFiles(bool bAllow)`<br>`bool AllowDropFiles()` | [Files](../Forms/DragAndDrop.md#files) can be dropped on it, from any form |

## Drawing

| Member | What it does |
|---|---|
| `void Invalidate()` | It has to be drawn again. That happens once, before the next event is handled |
| `void Invalidate(const Rect &rArea)` | Only a part of it |

The controls of the library do this themselves when something changes. Call it after changing what your own `OnPaint()` displays, or the
pixels of an `Image`.

## Events

Every event is an [EventHandler](../Forms/Events.md). Handlers get the control as `pSender`.

| Event | When |
|---|---|
| `Click` | It was clicked with the left button, and the button was released over it. Also by the keyboard, where a control has a key for it |
| `DoubleClick` | Twice within [`doubleClickTime`](../API/Preferences.md), half a second by default, at the same place. After the `Click` of the second click |
| `TextChanged` | `Text()` changed, by the user or by the application |
| `Resize` | Its size changed |
| `GotFocus`, `LostFocus` | It got or lost the keys |
| `ItemDrag` | An item was pressed and moved: the time to call `Form::DoDragDrop()` or `DoDragFiles()` |
| `DragOver` | Something is dragged over it: say with `Form::SetDragEffect()` what a drop does |
| `DragLeave` | It is not over it any more, or it was dropped |
| `DragDrop` | It was dropped on it. `Form::DragEffect()` says what to do |

| Drag effect | What a drop does |
|---|---|
| `DRAG_NONE` (0) | Nothing |
| `DRAG_COPY` (1) | Copies |
| `DRAG_MOVE` (2) | Moves |
| `DRAG_LINK` (3) | Opens or refers to it, and leaves it as it is |

## Defaults

A plain `Control` is 100 x 24 pixels at 0, 0. It is visible and enabled, not a tab stop, anchored at `ANCHOR_LEFT | ANCHOR_TOP`, with
`COLOR_PARENT` for both colors, and does not allow a drop. The pages of the other controls say what is different.

## For a control of your own

These are `protected`. Override them in a class of your own, see [Custom controls](../Forms/CustomControls.md). Mouse positions are
relative to the control.

| Function | When, and what the one of `Control` does |
|---|---|
| `void OnPaint(Painter *pPainter)` | Draw it. Fills it with `BackColor()` |
| `void OnMouseDown(const MOUSEEVENT *pMouse)`<br>`void OnMouseUp(const MOUSEEVENT *pMouse)`<br>`void OnMouseMove(const MOUSEEVENT *pMouse)` | The control that a button was pressed on gets everything until all buttons are up |
| `bool OnMouseWheel(const MOUSEEVENT *pMouse)` | Return `false` to give it to the parent |
| `void OnMouseEnter()`<br>`void OnMouseLeave()` | The mouse came over it, or left |
| `uint PointerAt(int iX, int iY)` | The [pointer shape](../API/Mouse.md#pointer-shapes) there, for a control with more than one. Returns what `SetPointer()` set |
| `bool TakesKey(const KEYPRESS *)` | Return `true` for keys that are its own, also when a menu item has them as its shortcut. `OnKeyDown()` gets those before the menu |
| `bool OnKeyDown(const KEYPRESS *pKey)` | Only with the focus. Return `false` to give the key to the form |
| `bool OnMnemonic(char cLetter)` | Alt with a letter was pressed. Return `true` if it was for this one |
| `void OnClick()`<br>`void OnDoubleClick()` | Raise `Click` and `DoubleClick` |
| `void OnTextChanged()`<br>`void OnResize()` | Raise `TextChanged` and `Resize` |
| `void OnFontChanged()` | The user chose another font for all forms: measure the text again. Draws it again |
| `ContextMenu *ClickMenu()` | The menu for a right click. Gives that of `SetContextMenu()` |
| `void MenuPosition(int *piX, int *piY)` | Where that menu goes for Shift+F10. Gives a place near the top left corner, and a list one below its selected item |
| `void OnGotFocus()`<br>`void OnLostFocus()` | Draw it again, and raise `GotFocus` and `LostFocus` |
| `void OnDescribe(FormDescription *pOut)` | Somebody wants to know what is on the form [as text](../Forms/FormDescription.md): add its state. Gives its text |
| `void OnDragOver(int iX, int iY)`<br>`void OnDragLeave()` | Before `DragOver` and `DragLeave`: display where a drop would go, and stop displaying it |

An override usually calls the one of the base class as well: without it, the event is not raised.

| Helper | What it tells |
|---|---|
| `bool IsMouseOver()` | The mouse is over it |
| `bool IsPressed()` | The left button was pressed on it, is still down, and is over it |
| `bool ShowsFocus()` | It has the focus and its form is active: draw the caret or the focus border |
| `bool DropShown()` | Something is dragged over it, and a drop would do something |
| `bool bItemPressed` | Set it in `OnMouseDown()` when the press was on an item that can be dragged. Without it, `ItemDrag` is not raised |
| `void MoveTo(int iX, int iY, int iWidth, int iHeight)` | Changes the bounds without drawing and without `OnResize()`. `Form` uses it |
| `int iX`<br>`int iY`<br>`int iWidth`<br>`int iHeight` | The bounds |
