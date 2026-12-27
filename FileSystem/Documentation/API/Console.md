# Console

`API/Console.h`. The text screen of the application. Every application has one, also when it runs in *Cmd* or in the background.

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	VIDEOSNAPSHOT *pBefore = Console::TakeSnapshot();
	const ushort uLine = Console::Height() - 1;

	Console::SetColor(WHITE, BLUE);
	Console::Clear();
	printf(2, 1, "The screen has %u x %u characters.", Console::Width(), Console::Height());
	Console::FillLine(0, 2, 0xC4, Console::Width());		//A line, in code page 437.

	Console::SetColor(BLACK, LIGHTGRAY);
	Console::ClearLine(0, uLine, Console::Width());
	Console::GotoXY(1, uLine);
	Keyboard::Pause("Press a key");

	Console::RestoreAndDeleteSnapshot(pBefore);
	return 0;
}
```

| Member | What it does |
|---|---|
| `void PutS(const char *sText)` | Writes text. `\n` starts a new line |
| `void PutCh(uchar c, bool bScroll = true)` | Writes one character. With `false`, one in the last place of the screen does not scroll it |
| `void Clear()` | Clears the screen in the current color, and goes to the top left |
| `void SetColor(uchar uForeColor, uchar uBackColor)` | The color of what is written next |
| `ushort GetAttributes()`<br>`void SetAttributes(ushort uAttributes)` | Both colors in one value: the background times 16, and the text. To change them and put them back |
| `void GetXY(ushort *uX, ushort *uY)`<br>`void GotoXY(ushort uX, ushort uY)` | Where the cursor is, from 0, 0 |
| `void ShowCursor()`<br>`void HideCursor()` | The blinking cursor |
| `ushort Width()`<br>`ushort Height()` | The size in characters, usually 80 x 25. Do not count on it |
| `void FillLine(ushort uX, ushort uY, uchar cChar, ushort uLength)` | Writes a character a number of times |
| `void ClearLine(ushort uX, ushort uY, ushort uLength)` | The same with spaces |
| `VIDEOSNAPSHOT *TakeSnapshot()` | Keeps all that is on the screen, with the cursor and the color, as a `VIDEOSNAPSHOT` |
| `void RestoreSnapshot(VIDEOSNAPSHOT *pVS)`<br>`void DeleteSnapshot(VIDEOSNAPSHOT *pVS)`<br>`void RestoreAndDeleteSnapshot(VIDEOSNAPSHOT *pVS)` | Displays it again, and frees it |

| Member of `VIDEOSNAPSHOT` | Meaning |
|---|---|
| `SYSSCREENINFO Info` | The size of the screen, the cursor and the color |
| `byte *pPage` | The characters and their colors, two bytes for each |

## printf()

| Function | Header | What it does |
|---|---|---|
| `void printf(const char *fmt, ...)` | `sprintf.H` | Writes where the cursor is |
| `void printf(ushort uX, ushort uY, const char *fmt, ...)` | `API/Console.h` | The same, but starts at a place on the screen |

[What the formats can be](Text.md#printf-and-snprintf) is less than in other systems.

The numbers of the second one have to be `ushort` or a constant. The applications of TediOS start their text with `\n` and not end with it,
like `printf("\nDone.")`, since the prompt does the same.

## Colors

| Color | Value | Color | Value |
|---|---|---|---|
| `BLACK` | 0 | `DARKGRAY` | 8 |
| `BLUE` | 1 | `LIGHTBLUE` | 9 |
| `GREEN` | 2 | `LIGHTGREEN` | 10 |
| `CYAN` | 3 | `LIGHTCYAN` | 11 |
| `RED` | 4 | `PINK` | 12 |
| `MAGENTA` | 5 | `LIGHTMAGENTA` | 13 |
| `BROWN` | 6 | `YELLOW` | 14 |
| `LIGHTGRAY` | 7 | `WHITE` | 15 |

The shell uses `LIGHTGRAY` on `BLACK`. Put the color back before the process exits.

In graphics mode, text that is printed is there when the application goes back to text mode.

## Long texts

`Pager` prints text and stops after each screen, until a key is pressed. `more` and `git` use it.

```cpp
Pager Text;
while(!Text.Stopped() && NextLine(sLine))
{
	Text.Write(sLine);			//With its "\n".
}
```

| Member | What it does |
|---|---|
| `void Write(const char *sText)` | Prints a text, which can end in the middle of a line. Nothing once it was stopped |
| `bool Stopped() const` | The user has pressed Q or Ctrl+C |

Space is the next screen, Enter the next line, and Q or Ctrl+C stop. Do not use it when `IsOutputPiped()` is `true`.
