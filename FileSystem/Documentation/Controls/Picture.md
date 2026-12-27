# Picture

`Forms/Picture.h`. Displays an [Image](../Libraries/Imaging.md), like a PNG or BMP file. Transparent parts display the `BackColor()`, which is
the color of the parent unless it is set. To zoom and scroll there is [ImageBox](ImageBox.md). Everything of [Control](Control.md) works
on it.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/Imaging/Icons.h"

class PictureForm : public Form {
public:
	PictureForm(void)
	{
		this->SetText("Picture");
		this->SetClientSize(260, 180);

		//An icon of TediOS. Icons owns it.
		this->Icon.SetBounds(16, 16, 32, 32);
		this->Icon.SetImage((Image *)Icons::Get("Computer", ICONS_LARGE));
		this->Add(&this->Icon);

		//A file. The control owns it.
		this->Photo.SetBounds(64, 16, 180, 110);
		this->Photo.SetSizeMode(PICTURE_ZOOM);
		this->Photo.SetBorder(true);
		this->Photo.SetBackColor(COLOR_CONTENT);
		this->Add(&this->Photo);

		this->Open.SetText("&Open...");
		this->Open.SetLocation(156, 140);
		this->Open.Click.Add(this, &PictureForm::OnOpen);
		this->Add(&this->Open);
	}

private:
	void OnOpen(Component *pSender)
	{
		OpenFileDialog Dialog;
		if(Dialog.ShowDialog(this) == DIALOG_OK && !this->Photo.Load(Dialog.FileName()))
		{
			MessageBox::Show(this, this->Photo.LoadErrorText(), "Picture", MB_OK, ICON_ERROR);
		}
	}

	Picture Icon;
	Picture Photo;
	Button Open;
};

extern "C" int ApplicationMain(void)
{
	PictureForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `bool Load(const char *sPath)` | Reads a file into an image that the picture owns. `false`: it displays nothing, and `LoadError()` says why |
| `uint LoadError()` | An [IMAGE_* code](../Libraries/Imaging.md#errors) of the last `Load()` |
| `const char *LoadErrorText()` | The same as a text |
| `void SetImage(Image *pImage)` | Displays an image that the application owns. Many pictures can share one. It must stay until the picture displays something else. Call `Invalidate()` after changing its pixels. `NULL` displays nothing |
| `Image *GetImage()` | What it displays, `NULL` for nothing |
| `void SetSizeMode(uint uMode)`<br>`uint SizeMode()` | Where the picture goes, see below |
| `void SetBorder(bool bBorder)`<br>`bool Border()` | A line around it. `false` by default |
| `Rect ImageRect()` | Where the picture is drawn, in the control. Empty if it displays nothing |

| Size mode | Value | Where the picture goes |
|---|---|---|
| `PICTURE_NORMAL` | 0 | At the top left, at its size. What does not fit is cut off. The default |
| `PICTURE_CENTER` | 1 | In the middle, at its size |
| `PICTURE_STRETCH` | 2 | As large as the control, even if that changes its shape |
| `PICTURE_ZOOM` | 3 | As large as fits without changing its shape, in the middle |
| `PICTURE_AUTOSIZE` | 4 | The control gets as large as the picture, and its border |

A scaled picture takes the nearest pixel. That keeps icons sharp, but a large photo made small looks rough. A disabled picture is drawn
half transparent.

## From Control

`Picture` is a [Control](Control.md), so it also has these. The links say what they do.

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

100 x 100 pixels, `PICTURE_NORMAL`, no border, not a tab stop.

`\apps\formtest\formtest C:\Pictures\Logo.png` opens the Pictures form of FormTest with a file. It tries every size mode, background and the disabled
look, with one image made in code that three pictures share.
| `const char *TypeName()` | `"Picture"`, for the form [as text](../Forms/FormDescription.md) |
