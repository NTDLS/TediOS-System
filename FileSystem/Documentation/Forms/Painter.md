# Painter, Rect, icons and colors

`Forms/Painter.h`. A `Painter` is what `OnPaint()` of a control draws with. Positions are relative to the control, and nothing outside of
the part that is being drawn again changes. Colors are `0x00RRGGBB`: `RGB(255, 128, 0)` makes one, and [names](#colors) are for those of the theme.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/Imaging/ApplicationIcon.h"
#include "Resources.h"

class Drawing : public Control {
protected:
	virtual void OnPaint(Painter *pPainter)
	{
		pPainter->FillRect(0, 0, this->Width(), this->Height(), COLOR_CONTENT);
		pPainter->DrawRect(0, 0, this->Width(), this->Height(), COLOR_BORDER);
		pPainter->FillCircle(50, 50, 30, RGB(255, 180, 60));
		pPainter->DrawLine(10, 100, 190, 110, RGB(0, 90, 200));
		pPainter->DrawText(100, 30, "Some text", COLOR_TEXT);
		pPainter->DrawTextFit(100, 50, "Some text that does not fit", COLOR_GRAY_TEXT, 90);
		pPainter->DrawTextAligned(Rect(0, 120, this->Width(), Painter::LineHeight()), "In the middle", COLOR_TEXT, TEXTALIGN_CENTER);
		pPainter->DrawIcon(10, 10, ICON_DIRECTORY);
		const Image *pIcon = Resources::Computer.GetImage();	//From Resources.yaml.
		if(pIcon)
		{
			pPainter->DrawImage(150, 70, pIcon, 128);		//Half transparent.
		}
	}
};

class DrawForm : public Form {
public:
	DrawForm(void)
	{
		this->SetText("Painter");
		this->SetClientSize(224, 174);
		this->Picture.SetBounds(12, 12, 200, 150);
		this->Add(&this->Picture);
	}

private:
	Drawing Picture;
};

extern "C" int ApplicationMain(void)
{
	DrawForm Main;
	return Application::Run(&Main);
}
```

## Shapes

| Member | What it draws |
|---|---|
| `void SetPixel(int iX, int iY, uint uColor)` | One pixel |
| `void FillRect(int iX, int iY, int iWidth, int iHeight, uint uColor)`<br>`void FillRect(const Rect &rArea, uint uColor)` | A filled rectangle |
| `void DrawRect(int iX, int iY, int iWidth, int iHeight, uint uColor)`<br>`void DrawRect(const Rect &rArea, uint uColor)` | A line of one pixel, just inside of the rectangle |
| `void DrawFocusRect(int iX, int iY, int iWidth, int iHeight, uint uColor)` | The same with dots, for the control with the focus |
| `void DrawLine(int iX1, int iY1, int iX2, int iY2, uint uColor)` | A line of one pixel |
| `void FillCircle(int iCenterX, int iCenterY, int iRadius, uint uColor)` | A filled circle |
| `void FillTriangle(int iX1, int iY1, int iX2, int iY2, int iX3, int iY3, uint uColor)` | A filled triangle |
| `void FillRoundRect(const Rect &rArea, int iRadius, uint uColor)`<br>`void DrawRoundRect(const Rect &rArea, int iRadius, uint uColor)` | A rectangle with round corners, filled or as a line |
| `void BlendPixel(int iX, int iY, uint uColor, uint uAlpha)`<br>`void BlendRect(const Rect &rArea, uint uColor, uint uAlpha)` | Mixed with what is there. 255 is all `uColor` |

## Text

Text has the font that the user chose in [Preferences](../API/Preferences.md). Its characters can all have another width, so measure text with
`TextWidth()` and `LineHeight()`, and do not count characters. The font of the BIOS has 256 characters of `CHAR_WIDTH` (8) x `LINE_HEIGHT` (16)
pixels. Text is [UTF-8](../API/Text.md), and lengths are in bytes.

| Member | What it draws |
|---|---|
| `int DrawText(int iX, int iY, const char *sText, uint uColor, int iLength = -1)` | Text until the end of the line, or `iLength` characters. Returns the width |
| `int DrawText(const Font *pFont, int iX, int iY, const char *sText, uint uColor, int iLength = -1)` | The same with another [font](../Libraries/Fonts.md). `NULL` is the one of the BIOS |
| `void DrawTextFit(int iX, int iY, const char *sText, uint uColor, int iMaxWidth)` | Ends with `...` when it is wider than `iMaxWidth` |
| `void DrawTextAligned(const Rect &rArea, const char *sText, uint uColor, uint uAlign)` | In a rectangle: `TEXTALIGN_LEFT` (0), `TEXTALIGN_CENTER` (1) or `TEXTALIGN_RIGHT` (2). Always in the middle from top to bottom |
| `int DrawMnemonic(int iX, int iY, const char *sText, uint uColor)` | Text with a `&`, like `"&File"`: the letter after it is underlined |
| `int DrawTextScaled(int iX, int iY, const char *sText, uint uColor, int iScale)` | Larger: `iScale` times the size, but at most 72 points. Returns the width |
| `int DrawBiosTextScaled(int iX, int iY, const char *sText, uint uColor, int iScale)` | The same with the font of the BIOS: every pixel of it becomes `iScale` x `iScale` pixels |
| `static int TextWidth(const char *sText, int iScale = 1)` | Static: the width of the first line. `iScale` is the one of `DrawTextScaled()` |
| `static int CharWidth(uint uCharacter)`<br>`static int LineHeight(int iScale = 1)` | Static: the width of a character, and the height of a line |
| `static int RowHeight()` | Static: the height of a line in a list, 18 or more |
| `static const Font *TextFont()` | Static: the font of the user, `NULL` for the one of the BIOS |
| `static const Font *FixedFont()` | Static: the same for text in columns. Also `NULL` if the font has no fixed width |
| `static int MnemonicWidth(const char *sText)`<br>`static char MnemonicOf(const char *sText)` | Static: the width without the `&`, and the letter after it as a capital (0 if there is none) |

Only the text is drawn. Fill the background first.

## Pictures

Pixels of an [Image](../Libraries/Imaging.md) that are not opaque are blended with what is there.

| Member | What it draws |
|---|---|
| `void DrawImage(int iX, int iY, const Image *pImage, uint uOpacity = 255)` | At its size |
| `void DrawImage(const Rect &rTarget, const Image *pImage, uint uOpacity = 255)` | Stretched to a rectangle |
| `void DrawImage(const Rect &rTarget, const Image *pImage, const Rect &rSource, uint uOpacity = 255)` | A part of it, like one icon of many in a row, stretched to a rectangle |
| `void DrawPixels(const Rect &rTarget, const uint *pPixels, int iWidth, int iHeight)` | Pixels of your own, 0x00RRGGBB without alpha, stretched to a rectangle. Much faster than a picture |
| `void DrawIcon(int iX, int iY, uint uIcon)` | One of the icons below |

`uOpacity` 255 draws it as it is. Less makes all of it more transparent: 128 is how disabled things look.

## Icons

| Icon | Value | Size | The picture |
|---|---|---|---|
| `ICON_NONE` | 0 | | Nothing |
| `ICON_DIRECTORY` | 1 | 16 | Directory |
| `ICON_FILE` | 2 | 16 | Document |
| `ICON_APPLICATION` | 3 | 16 | Application |
| `ICON_DISK` | 4 | 16 | HardDisk |
| `ICON_CD` | 5 | 16 | CDROM |
| `ICON_TRASH` | 6 | 16 | TrashEmpty |
| `ICON_INFORMATION` | 16 | 32 | Information |
| `ICON_WARNING` | 17 | 32 | Warning |
| `ICON_ERROR` | 18 | 32 | Abort |
| `ICON_QUESTION` | 19 | 32 | QuestionMark |

The small ones are `ICON_SIZE` (16) pixels, for lists and trees. The large ones are `ICON_LARGE_SIZE` (32), for message boxes. The pictures are compiled
into the Forms library. An application has its other icons in its [resources](../Guide/Resources.md).

## For the library

| Member | What it does |
|---|---|
| `Painter(uint *pPixels, int iWidth, int iHeight)` | Draws in these pixels. `Form` makes one, with its own pixels |
| `static bool LoadFont()` | Static: gets the font of the BIOS from the kernel. `Application::Initialize()` does it |
| `static bool UpdateTextFont()` | Static: reads which font the user chose. `true` if it is another one. `Application::RefreshPrefs()` does it |
| `static void SetOwnFontSize(int iSize)` | Static: a size for this application only, 8 to 12 like `fontSize` of the preferences, for one whose forms are laid out for it. 0 goes back to that of the user. Call it before the first form is made |
| `void SetOrigin(int iX, int iY)`<br>`void SetClip(const Rect &rClip)` | Where the control is, and what may change, both in the form |
| `void SetRecorder(FormDescription *pRecorder)` | A [FormDescription](FormDescription.md) gets every text that is drawn. `NULL` for none |
| `Rect Clip()` | What may change, relative to the control. A control with a lot to draw can skip what is outside of it |

## Rect

| Member | Meaning |
|---|---|
| `Rect()`<br>`Rect(int iX, int iY, int iWidth, int iHeight)` | An empty one, or this one |
| `int iX`<br>`int iY`<br>`int iWidth`<br>`int iHeight` | Its members, all public |
| `int Right() const`<br>`int Bottom() const` | The first pixel after it |
| `bool IsEmpty() const` | The width or height is 0 or less |
| `bool Contains(int iX, int iY) const` | The pixel is in it |
| `Rect Intersect(const Rect &rOther) const` | What is in both |
| `Rect Union(const Rect &rOther) const` | The smallest one that holds both. An empty one does not count |
| `Rect Offset(int iX, int iY) const` | The same one, moved |

## Colors

The names for the colors that all graphical applications share are in `Source/Common/UI/Theme.h`. The user chooses the [theme](../Guide/Themes.md) that they
come from, which has the list of all of them. The ones that are used the most:

| Name | For |
|---|---|
| `COLOR_CONTENT`, `COLOR_TEXT` | Behind lists and text boxes, and the text |
| `COLOR_FACE` | Behind the controls of a form, also with `COLOR_TEXT` |
| `COLOR_GRAY_TEXT` | Disabled text, details |
| `COLOR_BORDER`, `COLOR_LINE` | Lines around controls, and weaker ones |
| `COLOR_SELECT`, `COLOR_SELECT_TEXT` | What is selected |
| `COLOR_SELECT_DIM` | Selected, but something else has the focus. With `COLOR_TEXT` |
| `COLOR_ERROR` | Text about an error |
| `COLOR_LINK` | A link |
| `COLOR_DESKTOP` | 48, 96, 128, behind the forms. The same in all themes |
| `COLOR_PARENT` | In `Control.h`: the color of the parent, only for `SetBackColor()` and `SetForeColor()` |

They are no colors but names, which the functions of `Painter` look up. To calculate with one, use `Theme::Color(COLOR_CONTENT)`. A text of a fixed color
needs a fixed color behind it, and the other way around: `COLOR_TEXT` is light in a dark theme.

`UI_ROW_HEIGHT` (18), also in `Theme.h`, is the height of a line in lists.

The form keeps 24 bits for each color, and the kernel converts them to the screen. On a screen of 15 or 16 bits the lowest bits are
dropped.
