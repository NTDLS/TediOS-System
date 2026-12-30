# TextUI: full screen applications in text mode

`TextUI/TextScreen.h`. A title, a row of buttons, boxes, lists and a progress bar in the style of the tools of MS-DOS. `scandisk`, `defrag` and `install` are made with it.

In the [project](../Guide/Building.md#the-project-of-an-application): `TextUI`.

```cpp
#include "Common/Application/API.h"
#include "Common/TextUI/TextScreen.h"

class Hello : public TextScreen {
public:
	int Run(void)
	{
		VIDEOSNAPSHOT *pBefore = Console::TakeSnapshot();
		this->DrawBackground("Hello");
		this->ClearButtons();
		this->AddButton("Yes");
		this->AddButton("No");
		const uint uButton = this->ShowBox("Question", "Do you like it?", NULL);
		Console::RestoreAndDeleteSnapshot(pBefore);
		return (uButton == 0) ? 0 : 1;			//Also 1 for BUTTON_CANCEL.
	}
};

extern "C" int ApplicationMain(void)
{
	Hello Main;
	return Main.Run();
}
```

Derive a class from `TextScreen`. All members are `protected`:

| Member | What it does |
|---|---|
| `void DrawBackground(const char *sTitle)` | Clears the screen, with a title at the top |
| `void DrawText(ushort uY, uchar uColor, const char *sText)` | Replaces a whole line |
| `void DrawProgress(uint uPercent)` | The progress bar |
| `static void DrawFrame(uint uX, uint uY, uint uFrameWidth, uint uFrameHeight, const char *sTitle)` | A frame with a title, in the current color |
| `uint ShowBox(const char *sTitle, const char *sText, const char *sMore, bool bButtonsInBox = false)` | A box with a text, and `sMore` below it, which can be `NULL`. Waits for a button. The buttons are below the box, or in it with `bButtonsInBox` |
| `uint ShowList(const char *sTitle, const char *sText, const char * const *sItems, uint uCount, uint uFirst = 0)` | A box with a text and a list to choose from. The arrow keys move, Enter chooses, Escape and Ctrl+C cancel. Returns the index of the item, or `BUTTON_CANCEL`. An item has at most `TEXTSCREEN_BOX_WIDTH - 8` characters |
| `void ClearButtons()`<br>`void AddButton(const char *sText)`<br>`void DrawButtons()` | The buttons, at most `TEXTSCREEN_MAX_BUTTONS` (5). The first one is selected. The text is not copied, and its first letter also chooses the button |
| `uint HandleKey(const KEYPRESS *pKey)` | For a loop of your own: a key for the buttons. Returns the index of the button that was chosen, `NO_BUTTON`, or `BUTTON_CANCEL` |
| `uint WaitForButton()` | Returns the same, but only when one was chosen |
| `bool WaitForKey(KEYPRESS *pOut)` | The next key. `false` if Ctrl+C came |
| `static uint CutLine(const char **sText, uint uMax, char *sLine)` | Takes the next line of at most `uMax` characters from a text. `sLine` has room for one more. Returns its length |
| `ushort uWidth`<br>`ushort uHeight` | The size of the screen |
| `const char *sButtons[TEXTSCREEN_MAX_BUTTONS]`<br>`uint uButtons`<br>`uint uSelected` | The buttons, and which one is selected |

| Constant | Value | Meaning |
|---|---|---|
| `NO_BUTTON` | 0xFFFFFFFF | No button was chosen |
| `BUTTON_CANCEL` | 0xFFFFFFFE | Escape or Ctrl+C |
| `TEXTSCREEN_LEFT` | 4 | Where lines start |
| `TEXTSCREEN_BOX_WIDTH` | 64 | The width of a box |
| `CHAR_LINE`, `CHAR_VERTICAL` | 0x2500, 0x2502 | Lines. These are code points, for `Console::PutCh()` |
| `CHAR_TOP_LEFT`, `CHAR_TOP_RIGHT`, `CHAR_BOT_LEFT`, `CHAR_BOT_RIGHT` | 0x250C, 0x2510, 0x2514, 0x2518 | The corners of a frame |
| `CHAR_BAR`, `CHAR_BAR_EMPTY` | 0x2588, 0x2591 | The progress bar |
