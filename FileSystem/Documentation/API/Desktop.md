# Desktop and forms

`API/Desktop.h`, `API/FormSurface.h` and `API/HostedConsole.h`: what the [Forms library](../Forms/README.md) is built on. **Applications use Forms**,
and do not need this page. [How it works](../Forms/Design.md) explains the design.

A desktop is a console in graphics mode with the forms of several applications. An application is on the desktop of the application that started it.
One that was started elsewhere, like by a service from `Startup.yaml`, can get on it with `Desktop::Join()`. Forms applications do that by themselves.
The kernel keeps the forms, puts them on the screen, and sends the events. The application draws its own forms, all of them.

## Example

`Source/TestApps/DesktopTest` is a complete application that has forms without the Forms library. This is the least that one needs:

```cpp
#include "Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	SYSDESKTOPINFO Info;
	if(!Desktop::GetInfo(&Info) && !Desktop::Create(640, 480, 0x00306080))
	{
		return 1;
	}
	const uint uSize = 200;
	FormSurface Surface;
	if(!Surface.Create(100, 100, uSize, uSize, "Form"))
	{
		return 1;
	}
	uint *pPixels = Surface.Pixels();
	for(uint uPixel = 0; uPixel < uSize * uSize; uPixel++)
	{
		pPixels[uPixel] = 0x00FFFFFF;
	}
	Surface.Draw(0, 0, uSize, uSize);			//Draw first, then display it.
	Surface.SetState(FORMSTATE_NORMAL);
	Surface.Activate();

	FORMEVENT Event;
	while(Desktop::WaitEvent(&Event))				//Until Ctrl+C.
	{
		if(Event.uType == FORMEVENT_KEY && Event.Key.uKey == KEY_ESCAPE)
		{
			break;
		}
		if(Event.uType == FORMEVENT_MOUSE && (Event.Mouse.uButtons & MOUSEBUTTON_LEFT)
			&& Event.Mouse.iX >= 0 && Event.Mouse.iX < (int)uSize && Event.Mouse.iY >= 0 && Event.Mouse.iY < (int)uSize)
		{
			pPixels[Event.Mouse.iY * uSize + Event.Mouse.iX] = 0;
			Surface.Draw(Event.Mouse.iX, Event.Mouse.iY, 1, 1);
		}
	}
	return 0;
}
```

## Desktop

| Member | What it does |
|---|---|
| `bool Create(uint uWidth, uint uHeight, uint uColor)` | Turns the console into a desktop, in a size of `Graphics::GetMode()`. `false` if it is on one already |
| `bool GetInfo(SYSDESKTOPINFO *pOut)` | The desktop that the application is on, `false` if none |
| `bool IsRunning()` | There is a desktop, also when this application is not on it |
| `bool Join()` | Gets this application on the desktop that runs. `false` if there is none |
| `uint List(SYSFORMINFO *pOut, uint uMaxCount)` | All forms, from the top down, as `SYSFORMINFO`. Returns how many, also those that did not fit |
| `bool WaitEvent(FORMEVENT *pOut, uint uTimeout = WAIT_FOREVER)` | The next event for any form of this application. `false` if the time was up, or after Ctrl+C |
| `bool SetWorkArea(int iX, int iY, uint uWidth, uint uHeight)` | What maximized forms get. Only for the owner of the desktop, the application that created it |
| `bool SetSize(uint uWidth, uint uHeight)` | Another size of `Graphics::GetMode()`, for any application on the desktop, like *Preferences*. The forms stay, and get `FORMEVENT_SCREENSIZE`. The work area leaves out as much as before. `false` if it could not be set, then the desktop keeps the size that it had |
| `bool PreferencesChanged()` | After a change of the [preferences](Preferences.md), the theme or `path:` of [Startup.yaml](../Libraries/StartupFile.md): each application with a form gets `FORMEVENT_PREFERENCES`, and [Forms](../Forms/README.md) reads them again |
| `bool StartDrag(uint uForm, const char *const *sPaths, uint uCount, uint uButton)` | Drags files, while this button is down on the form. Until it is released, or Esc, the forms get the drag events below instead of the mouse. [Forms](../Forms/DragAndDrop.md) do this with `DoDragFiles()` |
| `char **GetDrag(uint uId, uint *pCount)` | The paths that are dragged, `uId` is the `uData` of the event. Release them with one `free()`. `NULL` when something else is dragged since then |
| `bool Activate(uint uForm)`<br>`bool SetState(uint uForm, uint uState)` | Any form, for the owner of the desktop, like a taskbar |
| `bool GetIcon(uint uForm, uint *pOut)` | The icon of any form, for a taskbar: `FORM_ICON_SIZE * FORM_ICON_SIZE` pixels, `0xAARRGGBB`. `false` if it has none. `uIcon` of its `SYSFORMINFO` is another number after each change |
| `bool SetTray(uint uForm, const SYSTRAYICON *pIcon)` | The icon of a form of this application beside the clock: 16 x 16 pixels, `0xAARRGGBB`, and a text. `NULL` removes it. [Forms](../Forms/Form.md) do this with `SetTrayIcon()` |
| `bool GetTray(uint uForm, SYSTRAYICON *pOut)` | That of any form, for a taskbar. `false` if it has none. `uTray` of its `SYSFORMINFO` is another number after each change |
| `bool ClickTray(uint uForm, uint uWhat, int iX, int iY)` | Only for the owner of the desktop: the form gets a `FORMEVENT_TRAY` with `TRAY_CLICK`, `TRAY_DOUBLECLICK` or `TRAY_MENU`, and the place on the screen |
| `bool Capture(uint uForm, uint *pOut, uint uWidth, uint uHeight)` | The pixels of any form, 0x00RRGGBB, also when others cover it or when it is minimized. With 0 instead of a form: the whole screen, without the pointer. `false` if it has another size than this |
| `bool RequestClose(uint uForm)` | Any form, as if the user closes it: it can ask a question first |
| `uint Describe(uint uForm, char *pOut, uint uBytes, uint uTimeout)` | What is on any form, [as text](../Forms/FormDescription.md). Returns the length, also if it did not fit. 0 if its application does not answer in time, in milliseconds |
| `bool AnswerDescribe(uint uId, const char *pText, uint uBytes)` | The answer to `FORMEVENT_DESCRIBE`. The Forms library does it. `false` if nobody waits for it any more |

`List()`, `Activate()`, `Capture()`, `RequestClose()` and `Describe()` also work for an application that is on no desktop, like a server.

| Member of `SYSDESKTOPINFO` | Meaning |
|---|---|
| `uint uWidth`<br>`uint uHeight` | The size of the screen |
| `uint uOwnerId` | The application that created it. When that ends, so does the desktop |
| `int iWorkX`<br>`int iWorkY`<br>`uint uWorkWidth`<br>`uint uWorkHeight` | The work area |

## FormSurface

| Member | What it does |
|---|---|
| `bool Create(int iX, int iY, uint uWidth, uint uHeight, const char *sTitle, uint uFlags = 0)` | A new form, hidden. Draw it and then display it with `SetState(FORMSTATE_NORMAL)` |
| `void Destroy()`<br>`bool IsOpen()` | The destructor does this too |
| `uint Handle()` | `uForm` of the events. 0 when closed |
| `bool SetBounds(int iX, int iY, uint uWidth, uint uHeight)` | Place and size. After a new size, draw all of it |
| `bool SetState(uint uState)`<br>`bool SetTitle(const char *sTitle)`<br>`bool Activate()` | |
| `bool SetIcon(const uint *pPixels)` | The picture on the taskbar: `FORM_ICON_SIZE * FORM_ICON_SIZE` (16 x 16) pixels, `0xAARRGGBB`. They are copied. `NULL` for none |
| `bool SetPreview(const FORMPREVIEW *pPreview)` | Displays a colored area below this form and over all others, a `FORMPREVIEW`: where the form will go. `NULL` removes it |
| `bool SetPointer(uint uShape)` | What the mouse pointer looks like while this form gets the mouse, a [`POINTER_*`](Mouse.md#pointer-shapes). Forms do this for their controls |
| `uint *Pixels()` | The pixels of the whole form, 0x00RRGGBB. The kernel uses the same memory. They move when the form gets a new size. `NULL` when closed |
| `bool Draw(uint uX, uint uY, uint uWidth, uint uHeight)` | Displays a part of the form, after its pixels were changed |
| `int X()`<br>`int Y()`<br>`uint Width()`<br>`uint Height()` | As they were set last |

| Flag | Value | Meaning |
|---|---|---|
| `FORM_BOTTOM` | 1 | Always below the others, like the background of Desktop |
| `FORM_TOPMOST` | 2 | Always above the others, like a menu |
| `FORM_NOTASKBAR` | 4 | Not on the taskbar |
| `FORM_NOACTIVATE` | 8 | A click does not take the keys from the active form |
| `FORM_NOMOUSE` | 16 | The mouse goes to what is below it |
| `FORM_NOMAXIMIZE` | 32 | Its size can not be changed, so it can not be maximized or docked |

| State | Value | Meaning |
|---|---|---|
| `FORMSTATE_HIDDEN` | 0 | Not on the screen |
| `FORMSTATE_NORMAL` | 1 | |
| `FORMSTATE_MINIMIZED` | 2 | Not on the screen, but on the taskbar |
| `FORMSTATE_MAXIMIZED` | 3 | The application sets its bounds to the work area itself |
| `FORMSTATE_LEFT`, `FORMSTATE_RIGHT` | 4, 5 | Docked: a half of the work area. The application sets these bounds too |
| `FORMSTATE_TOPLEFT`, `FORMSTATE_TOPRIGHT`, `FORMSTATE_BOTTOMLEFT`, `FORMSTATE_BOTTOMRIGHT` | 6 to 9 | A quarter |

`FORMCREATE` is what `Create()` gives the kernel. `SYSFORMINFO` has `uForm`, `uProcessId`, `iX`, `iY`, `uWidth`, `uHeight`, `uFlags`,
`uState`, `uIcon` (0 without an icon, see `GetIcon()`), `bActive` and `sTitle`, which is `FORM_TITLE_SIZE` (128) with the 0.

## FORMEVENT

`uType` says what it is, `uForm` which form it is for, and the others depend on the type:

| Type | Value | Meaning |
|---|---|---|
| `FORMEVENT_MOUSE` | 1 | `Mouse`, relative to the form. `iScreenX` and `iScreenY` are on the screen. The form that a button was pressed in gets all until it is released |
| `FORMEVENT_MOUSELEAVE` | 2 | The pointer has left the form |
| `FORMEVENT_KEY` | 3 | `Key` |
| `FORMEVENT_ACTIVATED` | 4 | It gets the keys now |
| `FORMEVENT_DEACTIVATED` | 5 | It does not get them any more |
| `FORMEVENT_STATE` | 6 | The owner of the desktop changed its state to `uData` |
| `FORMEVENT_DESKTOP` | 7 | Only for the owner of the desktop: something about the form `uForm` changed, see `List()` |
| `FORMEVENT_CONSOLE` | 8 | The console of the process `uData`, which this one hosts, changed |
| `FORMEVENT_SYSTEMKEY` | 9 | Only for the owner of the desktop: `Key`, one that is not for the active form. These are `KEY_LWIN` for the Windows key alone, all keys with `KEYMOD_WIN`, `KEY_PRINTSCREEN`, Ctrl+Shift+Esc and Alt+Tab. After Alt+Tab it gets all keys until Alt is released, which is a `KEY_ALT` |
| `FORMEVENT_CLOSE` | 10 | The system [shuts down](../Kernel/HyperV.md#shutting-down): close the form. If it is still open after 15 seconds, the process is terminated |
| `FORMEVENT_SCREENSIZE` | 11 | The desktop has another size, see `GetInfo()`. The form is where it was, which can be off the screen. [Forms](../Forms/Form.md) move themselves |
| `FORMEVENT_PREFERENCES` | 12 | The user changed the preferences or the theme. Once for each process, for any form of it. [Forms](../Guide/Themes.md) read them and draw everything again |
| `FORMEVENT_DRAG` | 13 | Files are dragged over it: `Mouse`, with the button that drags as `uChanged`. `uData` is for `GetDrag()` |
| `FORMEVENT_DROP` | 14 | They were dropped on it, the same |
| `FORMEVENT_DRAGLEAVE` | 15 | They are not over it any more, or Esc was pressed |
| `FORMEVENT_DRAGEND` | 16 | For the form that called `StartDrag()`: it is over |
| `FORMEVENT_DESCRIBE` | 17 | Somebody wants to know what is on it. `uData` is the `uId` for `AnswerDescribe()` |
| `FORMEVENT_POWER` | 18 | The battery, the lid or the brightness changed. Once for each process. Forms get [`OnPowerChanged()`](../Forms/Form.md) |
| `FORMEVENT_TRAY` | 19 | Its icon beside the clock was clicked: `uData` is `TRAY_*`, `iScreenX` and `iScreenY` are where |

There is no event to draw: the kernel has the pixels of every form.

## HostedConsole

Displays the console of another process in this one, like *Cmd*. [ConsoleView](../Controls/ConsoleView.md) is the control for it.

| Member | What it does |
|---|---|
| `uint Start(const char *sPath, const char *sArguments, uint *pId, const SYSCONSOLESTART *pOptions = NULL, const char *sDirectory = NULL)` | Like `StartApplication()`, but this application displays its console. Options can be left out |
| `bool Attach(uint uProcessId, uint *pId)` | Displays the console that a running process is on. `*pId` is for the other members. See [below](#attaching) |
| `bool Detach(uint uId)` | Lets go of an attached console, its processes go on |
| `bool GetInfo(uint uId, SYSCONSOLEINFO *pOut)` | A `SYSCONSOLEINFO`. `false` once it was killed. The next change after it sends a `FORMEVENT_CONSOLE` |
| `bool ReadLines(uint uId, uint uLine, uint uCount, SCREENCELL *pOut)` | Lines of the console, `uWidth` cells for each. `SCREENCELL_CHARACTER()` of a cell is its code point, `SCREENCELL_ATTRIBUTES()` its colors |
| `bool SendKey(uint uId, const KEYPRESS *pKey)` | Gives it a key |
| `bool Break(uint uId)` | Ctrl+C |
| `bool WaitForChange(uint uId, uint uTimeout)` | For an application without forms: waits for the next change after `GetInfo()`. `false` if the time was up, or the console is gone |

### Attaching

`Attach()` works for a console that `SYS_PROCESS_START` made and that nothing else displays. It does not work for the console of the first shell or of a desktop, nor
for one in graphics mode or with a pipe, nor for the own one. `PROCESSINFO::uConsoleFlags` says beforehand whether it does.

- `uId` is the process that the console was started for, which can be another one than `uProcessId`.
- The console keeps its size. Lines that scrolled off before are gone: the history starts when a host comes.
- When the host ends or calls `Detach()`, the processes go on, and their keys come from the keyboard again. A started one is ended instead.
- When its process exits, the host keeps the last text, as with a started one.

The options are a `SYSCONSOLESTART`. A member that is 0 keeps the normal value:

| Member of `SYSCONSOLESTART` | Meaning |
|---|---|
| `ushort uWidth`<br>`ushort uHeight` | The size of the console, with at most `CONSOLE_MAX_CELLS` (7920) characters. It can not change later. Without it, the console is as large as the first one |
| `bool bTextOnly` | Applications on it can not use graphics, and the host gets no `FORMEVENT_CONSOLE`: use `WaitForChange()`. `sshserv` does this |

| Member of `SYSCONSOLEINFO` | Meaning |
|---|---|
| `ushort uWidth`<br>`ushort uHeight` | The size of its screen in characters |
| `ushort uX`<br>`ushort uY`<br>`bool bCursor` | The cursor, and whether it is displayed |
| `uint uFirstLine`<br>`uint uTopLine` | Lines are counted from the start. The oldest one that is kept, and the first one of the screen |
| `int iExitCode` | The exit code, once it has ended |
| `bool bGraphics` | An application on it uses graphics, and has the whole screen |
| `uint uResult` | `PROCESS_RUNNING`, or how it [ended](Applications.md#processresult) |

`CONSOLE_HISTORY_LINES` (500) lines that scrolled off are kept. When the host ends, so does the other application.
