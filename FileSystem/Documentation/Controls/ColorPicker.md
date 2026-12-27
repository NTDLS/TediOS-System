# ColorPicker

`Forms/ColorPicker.h`. Chooses a color: two rows of squares, and at the right of them a box to type one like `#306080`. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"

class ColorForm : public Form {
public:
	ColorForm(void)
	{
		static const uint uColors[] = { RGB(200, 60, 60), RGB(60, 140, 60), RGB(60, 90, 200) };
		this->SetText("ColorPicker");
		this->SetClientSize(336, 130);
		this->Picker.SetLocation(12, 12);
		this->Picker.SetColors(uColors, 3);
		this->Picker.ColorChanged.Add(this, &ColorForm::OnColor);
		this->Add(&this->Picker);
		this->Sample.SetBounds(12, 72, 312, 46);
		this->Sample.SetBorderStyle(PANELBORDER_LINE);
		this->Add(&this->Sample);
		this->Picker.SetColor(uColors[1]);
	}

private:
	void OnColor(Component *pSender)
	{
		this->Sample.SetBackColor(this->Picker.Color());
	}

	ColorPicker Picker;
	Panel Sample;
};

extern "C" int ApplicationMain(void)
{
	ColorForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetColors(const uint *pColors, int iCount)` | The squares, at most 16: `COLORPICKER_COLUMNS` (8) in each of `COLORPICKER_ROWS` (2) rows. The array is not copied. Without this they are the 16 colors that every PC had |
| `void SetColor(uint uColor)`<br>`uint Color()` | `0x00RRGGBB`. It does not have to be one of the squares. For one of the [theme](../Guide/Themes.md), use `Theme::Color()` |
| `bool IsValid()` | `false` while what is typed is no color. `Color()` is still the last one then |

| Event | When |
|---|---|
| `ColorChanged` | It is another color, also by `SetColor()` |

The arrow keys choose a square while the squares have the focus.

## From Control

`ColorPicker` is a [Control](Control.md), so it also has these. The links say what they do.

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

## Defaults

`COLORPICKER_WIDTH` x `COLORPICKER_HEIGHT` (312 x 52) pixels, black. Its size does not change what is in it.
| `const char *TypeName()` | `"ColorPicker"`, for the form [as text](../Forms/FormDescription.md) |
