# ConsoleView

`Forms/ConsoleView.h`. Displays the console of a process that it starts, like the shell in `cmd`. The application works as on a screen of its
own, and gets the keys. Everything of [Control](Control.md) works on it.

It draws with `Cascadia Mono` at 10 points, so it shows Latin, Greek, Cyrillic, symbols and lines for boxes; what that font does not have
comes from DejaVu Sans Mono. Without the font on the disk, it uses the one of the BIOS, which only has the characters of code page 437.

## Example

```cpp
#include "Common/Forms/Forms.h"

class ConsoleForm : public Form {
public:
	ConsoleForm(void)
	{
		this->SetText("ConsoleView");
		this->SetClientSize(660, 400);
		this->View.SetBounds(0, 0, 660, 400);
		this->View.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->View.Ended.Add(this, &ConsoleForm::OnEnded);
		this->Add(&this->View);
	}

	bool Start(void)
	{
		char sPath[APPLICATION_MAX_PATH];
		if(!FindInstalledApplication("SHELL", sPath) || this->View.Start(sPath, "NOSTARTUP") != PROCESS_EXITED)
		{
			return false;
		}
		this->SetClientSize(this->View.FullWidth(), this->View.FullHeight());
		return true;
	}

protected:
	//The kernel tells the form that the console changed, and the form tells the control.
	virtual void OnConsoleChanged(uint uProcessId) { this->View.ConsoleChanged(uProcessId); }

private:
	void OnEnded(Component *pSender) { this->Close(); }

	ConsoleView View;
};

extern "C" int ApplicationMain(void)
{
	ConsoleForm Main;
	if(!Main.Start())
	{
		MessageBox::Show(NULL, "The shell could not be started.", "ConsoleView", MB_OK, ICON_ERROR);
		return 1;
	}
	return Application::Run(&Main);
}
```

## Members

| Member | What it does |
|---|---|
| `uint Start(const char *sPath, const char *sArguments)` | Starts an application on a console that this control displays. Only once. Returns `PROCESS_EXITED` if it started, otherwise another [PROCESSRESULT](../API/Applications.md#processresult) |
| `bool Attach(uint uProcessId)` | Instead of `Start()`: displays the console that a process is on already, see [HostedConsole](../API/Desktop.md#attaching). It keeps its size. `false` if it can not be attached |
| `void SetScreenSize(int iColumns, int iLines)` | The size of the screen of the application, before `Start()`. Otherwise it is that of the first console, which can be larger than a form should be |
| `void ConsoleChanged(uint uProcessId)` | Call it from `OnConsoleChanged()` of the form. Without it, nothing is drawn |
| `int FullWidth()`<br>`int FullHeight()` | The size that displays the whole screen of the application, after `Start()` |
| `void Copy()`<br>`void Paste()`<br>`void SelectAll()`<br>`bool CanCopy()`<br>`bool CanPaste()` | For a menu. The [clipboard](../API/Clipboard.md) is that of all applications |
| `bool CanCut()`<br>`void Cut()` | Only there because an [EditTarget](../API/Clipboard.md#editmenu) has them: `false`, and nothing. Text of a console can not be cut |
| `bool IsRunning()` | The process has not exited |
| `uint Result()` | How it ended, a `PROCESSRESULT` |
| `int ExitCode()` | Its exit code, if the result is `PROCESS_EXITED` |
| `Ended` | Event: the process has exited. Its last text is still displayed |

The process is terminated when the control is destroyed. One of an attached console goes on.

## Keys and mouse

| Input | What it does |
|---|---|
| Shift+Page Up, Shift+Page Down, the wheel, the scroll bar | Displays the last lines that scrolled off |
| Dragging, a double click | Selects text, or a word. Also the lines that scrolled off. Shift+click selects up to there |
| Ctrl+C | Copies what is selected. Without a selection, it stops the application in the view |
| Ctrl+Insert | Copies |
| Ctrl+V, Shift+Insert | Go to the application. When it asks for a line of text, the kernel types the clipboard, also several lines |
| A right click | A menu to copy and paste, unless `SetContextMenu()` was called |
| Enter | Displays an application that uses graphics again: such an application gets the whole screen |
| Every other key | Goes to the application |

## From Control

`ConsoleView` is a [Control](Control.md), so it also has these. The links say what they do.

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

A black background, a tab stop.

## Constants

Private, in `ConsoleView.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `CONSOLEVIEW_COLUMNS` | 65536 | A place in the text is a number: the line times this, and the column |
| `BLINK_INTERVAL` | 500 | Milliseconds that the cursor is displayed, and then hidden |

[HostedConsole](../API/Desktop.md#hostedconsole) is the API below this control, for an application that wants to read the console itself.
| `const char *TypeName()` | `"ConsoleView"`, for the form [as text](../Forms/FormDescription.md) |
