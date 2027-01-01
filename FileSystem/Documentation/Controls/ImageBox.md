# ImageBox

`Forms/ImageBox.h`. Displays an [Image](../Libraries/Imaging.md) that can be larger than the control, with zoom from 12% to 3200% and scroll
bars. ImageView and Paint use it. For a picture on a form, [Picture](Picture.md) is simpler. Everything of [Control](Control.md) works
on it.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/sprintf.H"

class ViewForm : public Form {
public:
	ViewForm(void)
	{
		this->SetText("ImageBox");
		this->SetClientSize(400, 300);

		//A picture made here: a color for every pixel.
		this->Photo.Create(256, 256, ARGB(255, 0, 0, 0));
		for(int iY = 0; iY < 256; iY++)
		{
			for(int iX = 0; iX < 256; iX++)
			{
				this->Photo.SetPixel(iX, iY, ARGB(255, iX, iY, 128));
			}
		}

		this->Status.SetText("Ctrl and the wheel zoom");
		this->iZoomPanel = this->Status.AddPanel(60);
		this->SetStatusBar(&this->Status);

		const Rect rContent = this->ContentRect();
		this->Box.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
		this->Box.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Box.SetPanning(true);
		this->Box.ZoomChanged.Add(this, &ViewForm::OnZoom);
		this->Box.SetImage(&this->Photo);
		this->Box.SetFit();
		this->Add(&this->Box);
		this->OnZoom(NULL);
	}

private:
	void OnZoom(Component *pSender)
	{
		char sText[16];
		snprintf(sText, sizeof(sText), "%d%%", this->Box.Percent());
		this->Status.SetPanelText(this->iZoomPanel, sText);
	}

	Image Photo;
	ImageBox Box;
	StatusBar Status;
	int iZoomPanel;
};

extern "C" int ApplicationMain(void)
{
	ViewForm Main;
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `void SetImage(Image *pImage)`<br>`Image *GetImage()` | What it displays. The application owns it. `NULL` displays nothing |
| `void ImageChanged()` | Call it when the image has another size, or was loaded again |
| `void InvalidateImage(const Rect &rPixels)` | Call it when only pixels changed: this part of the image, in pixels of the image, is drawn again |
| `void SetFit()`<br>`bool IsFit()` | All of the image is seen, made smaller when it has to be. It stays that way when the control changes size, until the zoom is set |
| `void SetZoom(int iZoom)` | The zoom in eighths: 8 is 100%. The middle stays in the middle |
| `void ZoomIn()`<br>`void ZoomOut()` | Twice as large, or half |
| `int Percent()` | The zoom as a percentage, also when it fits |
| `void SetPanning(bool bPanning)` | The left button drags the picture around, and the wheel zooms without Ctrl. The pointer is a hand over a picture that is larger than the control. `false` by default |
| `Rect ImageRect()` | Where the image is in the control, with the parts that can not be seen |
| `bool PixelAt(int iX, int iY, int *pX, int *pY)` | The pixel of the image at a place in the control. `false` if that is beside the image. The pixel is then outside of it, which is useful for a line that is drawn past the edge |
| `ZoomChanged` | Event: the zoom changed |

## Keys and mouse

| Input | What it does |
|---|---|
| The arrows | Scroll by `SCROLL_STEP` |
| Page Up, Page Down | Scroll by a page |
| `+` or `=`, `-` | Zoom in, zoom out |
| `1` | 100% |
| The wheel | Scrolls, with Shift to the side. With Ctrl, or with panning, it zooms at the mouse |
| Dragging | Moves the picture, with panning |

## From Control

`ImageBox` is a [Control](Control.md), so it also has these. The links say what they do.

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

A tab stop, 100%, no panning. Beside the image it is `COLOR_THUMB`. Transparent parts of the image display gray squares.

## Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `IMAGEBOX_MIN_ZOOM` | `ImageBox.h` | 1 | 12%: one pixel on the screen for eight of the image |
| `IMAGEBOX_ACTUAL` | `ImageBox.h` | 8 | 100% |
| `IMAGEBOX_MAX_ZOOM` | `ImageBox.h` | 256 | 3200% |
| `SQUARE_SIZE` | `ImageBox.cpp` | 8 | The size of the squares behind transparent parts |
| `SCROLL_STEP` | `ImageBox.cpp` | 16 | Pixels that an arrow scrolls. The wheel scrolls this for each of the [`wheelLines`](../API/Preferences.md) |
| `COLOR_SQUARE`, `COLOR_SQUARE_2` | `ImageBox.cpp` | | The two grays of the squares |

The zoom doubles with each step, so that every pixel of the image has the same size on the screen.
| `const char *TypeName()` | `"ImageBox"`, for the form [as text](../Forms/FormDescription.md) |
