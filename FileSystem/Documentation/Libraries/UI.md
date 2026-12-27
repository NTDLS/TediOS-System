# UI: the whole screen

`Source/Common/UI`. Drawing and dialogs for an application that has the whole screen to itself, like `edit`, `fileman` and `vidtest`. Such an application
runs from the shell, and not on the desktop. **For a new application, [Forms](../Forms/README.md) is nearly always better.**

Name `UI` in the [project](../Guide/Building.md#the-project-of-an-application).

```cpp
#include "Common/Application/API.h"
#include "Common/UI/Canvas.h"
#include "Common/UI/Dialogs.h"

extern "C" int ApplicationMain(void)
{
	int iWidth;
	int iHeight;
	Canvas Screen;
	if(!Canvas::PickMode(&iWidth, &iHeight) || !Screen.Initialize(iWidth, iHeight)
		|| !Graphics::Start(iWidth, iHeight))
	{
		return 1;
	}
	Mouse::ShowPointer();

	Screen.FillRect(0, 0, iWidth, iHeight, COLOR_FACE);
	Screen.DrawText(20, 20, "Hello", COLOR_TEXT, 3);
	Screen.DrawCircle(iWidth / 2, iHeight / 2, 80, COLOR_SELECT);
	Screen.Show();								//Nothing is visible before this.

	Dialogs Ask;
	Ask.Initialize(&Screen);
	char sName[40] = "";
	if(Ask.InputText("Name", "Your name:", sName, sizeof(sName)))
	{
		Ask.Message("Hello", sName);
	}
	Screen.Destroy();
	return 0;
}
```

## Canvas

An image of the whole screen in the memory of the process. Colors are `0x00RRGGBB`, or a `COLOR_*`. Everything outside of it is ignored.

| Member | What it does |
|---|---|
| `static bool Canvas::PickMode(int *pWidth, int *pHeight)` | The largest of 1024 x 768, 800 x 600 and 640 x 480 that the screen has |
| `bool Initialize(int iWidth, int iHeight)`<br>`void Destroy()` | Its memory, and the font |
| `int Width()`<br>`int Height()` | |
| `void SetPixel(int iX, int iY, uint uColor)` | |
| `void FillRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor)`<br>`void DrawRect(int iX, int iY, int iRectWidth, int iRectHeight, uint uColor)` | A filled rectangle, or only its line |
| `void DrawLine(int iX1, int iY1, int iX2, int iY2, uint uColor)`<br>`void DrawCircle(int iCenterX, int iCenterY, int iRadius, uint uColor)` | |
| `void DrawText(int iX, int iY, const char *sText, uint uColor, int iScale)`<br>`void DrawChar(int iX, int iY, unsigned char cCharacter, uint uColor, int iScale)` | Text. Each pixel of the font becomes `iScale` pixels |
| `void DrawTextFit(int iX, int iY, const char *sText, uint uColor, int iMaxWidth)` | Ends with `...` when it is too wide |
| `void DrawCell(int iX, int iY, unsigned char cCharacter, uint uColor, uint uBackground)` | A character with its background, the fast way to draw a grid of text |
| `void SaveRect(int iX, int iY, int iRectWidth, int iRectHeight, uint *pBuffer)`<br>`void RestoreRect(int iX, int iY, int iRectWidth, int iRectHeight, const uint *pBuffer)` | Copies a part to memory, and back |
| `bool Show()`<br>`bool Show(int iX, int iY, int iRectWidth, int iRectHeight)` | Displays all of it, or a part |

## Dialogs

They are drawn over what is on the canvas and wait for an answer. The application draws everything again afterwards.

| Member | What it does |
|---|---|
| `void Initialize(Canvas *pScreen)` | Where to draw |
| `void Message(const char *sTitle, const char *sText)` | A text with OK |
| `bool Confirm(const char *sTitle, const char *sText)` | Yes or No |
| `int Ask(const char *sTitle, const char *sText, const char **sButtons, int iButtons)` | Buttons of your own. Returns the index, -1 for Esc. The first letter of a button also chooses it |
| `bool InputText(const char *sTitle, const char *sPrompt, char *sInOut, int iMaxSize, bool bExact = false)` | A line of text. `false` if it was cancelled or left empty. With `bExact`, spaces at the ends stay and it can be empty |
| `int Menu(int iX, int iY, const char **sItems, const bool *pEnabled, int iCount)` | A menu. An item is `"Text"`, `"Text\tShortcut"` or `"-"`. Returns the index, or one of `MENU_*` |
| `int MenuWidth(const char **sItems, int iCount)` | How wide that would be |
| `MOUSEEVENT LastEvent` | The click outside of a menu that closed it |
| `void ShowProgress(const char *sTitle, const char *sText, ui64 uDone, ui64 uTotal)` | Displays how far something is. Does not wait |
| `void ResetCancel()`<br>`bool Cancelled()` | Esc or Ctrl+C was pressed since then |
| `void DrawDialog(int iX, int iY, int iWidth, int iHeight, const char *sTitle)`<br>`void DrawButton(int iX, int iY, int iWidth, int iHeight, const char *sText, bool bEnabled, bool bDefault)` | Only the drawing, for a dialog of your own |

| Constant | Value | Meaning |
|---|---|---|
| `MENU_CANCEL` | -1 | Esc or Ctrl+C |
| `MENU_PREVIOUS` | -2 | The left arrow: the menu to the left in a menu bar |
| `MENU_NEXT` | -3 | The right arrow |
| `MENU_OUTSIDE` | -4 | A click outside of the menu |
| `UI_MAX_TEXT` | 512 | The longest text that `InputText()` takes, with the 0 |

Private, in `Dialogs.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `DIALOG_WIDTH` | 480 | The width of a dialog |
| `DIALOG_TITLE` | 22 | The height of its title |
| `DIALOG_MARGIN` | 12 | Pixels at the sides |
| `DIALOG_BUTTON_W`, `DIALOG_BUTTON_H` | 90, 24 | The size of a button |
| `MENU_ROW` | 20 | The height of an item of a menu |
| `MAX_TEXT_LINES` | 24 | The most lines of text |

## Theme.h

The names for the colors of all graphical applications, also those with forms. They are listed in [Themes](../Guide/Themes.md#the-colors). `Initialize()` of the canvas reads the theme.
