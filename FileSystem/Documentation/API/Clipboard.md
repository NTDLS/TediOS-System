# Clipboard

`API/Clipboard.h`. One text that all applications share, or a list of files, or a picture. The kernel keeps it, so it stays when the application that copied it has exited, and it is the
same on the desktop and in the shell.

```cpp
#include "Common/Application/API.h"
#include "Common/STDLib.H"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	uint uLength;
	char *pText = Clipboard::GetText(&uLength);
	if(pText)
	{
		printf("\n%u characters are replaced.", uLength);
		free(pText);
	}
	return Clipboard::SetText("Hello", 5) ? 0 : 1;
}
```

| Function | What it does |
|---|---|
| `SetText(pText, uLength)` | Replaces what is in it. `false` if it is longer than `CLIPBOARD_MAX_SIZE` (80 MB), or without memory. A length of 0 makes it empty |
| `GetText(&uLength)` | A copy, with a null at the end. Release it with `free()`. `NULL` if it is empty, or without memory |
| `HasText()` | There is a text to paste |
| `SetFiles(sPaths, uCount, bMove)` | Files and directories, with complete paths, instead of a text. `bMove` is for *Cut*. `false` if it is too much, or without memory |
| `GetFiles(&uCount, &bMove)` | The paths. Release them with one `free()`. `NULL` if it has none, or without memory |
| `HasFiles()` | There are files to paste |
| `SetPicture(pPixels, iWidth, iHeight)` | A picture, with pixels of 0xAARRGGBB, line by line. `false` if it is too large, or without memory |
| `GetPicture(&iWidth, &iHeight)` | Its pixels. Release them with `free()`. `NULL` if it has none, or without memory |
| `HasPicture()` | There is a picture to paste |
| `Clear()` | Makes it empty |
| `Changes()` | A number that is another one after each change by any application. With that you notice a copy, without comparing the text. `SetText(pText, uLength, &uChange)` gives the one of your own, and so do `SetFiles()` and `SetPicture()` |

Lines end with `\n`. It has a text, files or a picture, only one of them.

Only the paths of files are copied. Whoever pastes them reads the files then: `FileSystem::CopyTree()` copies one with everything in it. After pasting with
`bMove`, delete the originals or use `FileSystem::Move()`, and call `Clear()`, because they are not there any more.

## Who uses it

- [TextBox](../Controls/TextBox.md), [TextEditor](../Controls/TextEditor.md), [DataGrid](../Controls/DataGrid.md) and [ConsoleView](../Controls/ConsoleView.md),
  so nearly every application with forms, without doing anything for it.
- [`Keyboard::GetText()`](Keyboard.md): Ctrl+V and Shift+Insert paste. The end of a line in the clipboard is Enter, and what comes after it is typed when
  the application asks for its next line. So several commands can be pasted into the shell. Ctrl+C throws away the rest.
- `explore` and `fileman`: files and directories. What one of them copies, the other one can paste.
- [`rdpserv`](../Guide/Applications.md#rdpserv): text and files that are copied in TediOS can be pasted on the PC that is connected, and the other way around.
- [Desktop](../Guide/Desktop.md#keys) copies a picture of the screen with Print Screen, and [Paint](../Guide/Applications.md#paint) copies and pastes pictures. `rdpserv` does not pass them on.
- The application `edit`, and the application `clip`: `dir | clip` copies, `clip` displays it.

For a control of your own, `EditMenu` in `Forms/EditMenu.h` is the menu with *Cut*, *Copy*, *Paste* and *Select all*. The control is an `EditTarget`, and
returns the menu from `ClickMenu()`: see `TextBox.cpp`.
