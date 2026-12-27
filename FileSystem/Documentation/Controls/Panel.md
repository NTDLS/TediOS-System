# Panel

`Forms/Panel.h`. Holds other controls, which move with it and are anchored to it. Hiding or disabling it hides or disables them all.
Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class PanelForm : public Form {
public:
	PanelForm(void)
	{
		this->SetText("Panel");
		this->SetClientSize(300, 160);

		this->UseProxy.SetText("Use a proxy");
		this->UseProxy.SetLocation(16, 12);
		this->UseProxy.CheckedChanged.Add(this, &PanelForm::OnUseProxy);
		this->Add(&this->UseProxy);

		this->Proxy.SetBorderStyle(PANELBORDER_GROUP);
		this->Proxy.SetText("Proxy");					//The title, in the border.
		this->Proxy.SetBounds(16, 44, 268, 100);		//Before adding what is anchored at the right.
		this->Proxy.SetEnabled(false);
		this->Add(&this->Proxy);

		this->HostLabel.SetText("Host:");
		this->HostLabel.SetLocation(8, 12);				//In the panel, not in the form.
		this->Host.SetBounds(70, 8, 170, 24);
		this->Proxy.Add(&this->HostLabel);				//Added to the panel.
		this->Proxy.Add(&this->Host);
	}

private:
	void OnUseProxy(Component *pSender) { this->Proxy.SetEnabled(this->UseProxy.Checked()); }

	CheckBox UseProxy;
	Panel Proxy;
	Label HostLabel;
	TextBox Host;
};

extern "C" int ApplicationMain(void)
{
	PanelForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetBorderStyle(uint uBorder)` | One of the borders below |
| `void SetText(const char *sText)`<br>`const char *Text()` | The title, only displayed with `PANELBORDER_GROUP` |
| `Rect ClientRect()` | Where its children are: inside the border |

| Border | Value | How it looks | `ClientRect()` |
|---|---|---|---|
| `PANELBORDER_NONE` | 0 | No border, the default | All of the panel |
| `PANELBORDER_LINE` | 1 | A line of one pixel | One pixel less on each side |
| `PANELBORDER_GROUP` | 2 | A line with the text at the top, like a group box | 6 pixels less at the left and right, `Painter::LineHeight() + 2` at the top, 6 at the bottom |

Set the border before placing the children, as their positions are in `ClientRect()`.

## From Control

`Panel` is a [Control](Control.md), so it also has these. The links say what they do.

| For | Members |
|---|---|
| [Text](Control.md#state) | `SetText(sText)`, `Text()` |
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

## Defaults

200 x 100 pixels, no border, the colors of its parent, not a tab stop.
| `const char *TypeName()` | `"Panel"`, for the form [as text](../Forms/FormDescription.md) |
