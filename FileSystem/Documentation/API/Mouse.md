# Mouse

`API/Mouse.h`. The mouse only works in [graphics mode](Graphics.md). In an application with forms, controls get the same `MOUSEEVENT` in
`OnMouseDown()` and the others.

```cpp
#include "Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	if(!Graphics::Start(640, 480))
	{
		return 1;
	}
	Mouse::ShowPointer();
	uint *pScreen = (uint *)calloc(640 * 480, sizeof(uint));
	bool bEnd = !pScreen;
	while(!bEnd && !Keyboard::KillCommand())
	{
		WaitForInput();

		//Take all that has happened, then draw once.
		KEYPRESS Key;
		MOUSEEVENT Event;
		while(Keyboard::TryGetKey(&Key))
		{
			bEnd = bEnd || Key.uKey == KEY_ESCAPE;
		}
		while(Mouse::TryGetEvent(&Event))
		{
			if(Event.uButtons & MOUSEBUTTON_LEFT)
			{
				pScreen[Event.iY * 640 + Event.iX] = 0x00FFFF00;		//Draws while the button is down.
			}
		}
		Graphics::Draw(pScreen, 0, 0, 640, 480);
	}
	free(pScreen);
	return 0;
}
```

| Member | What it does |
|---|---|
| `bool Mouse::ShowPointer()` | Displays the pointer, which the kernel draws. `false` if there is no mouse |
| `void Mouse::HidePointer()` | Hides it. An application starts without it |
| `bool Mouse::TryGetEvent(MOUSEEVENT *pOut)` | The next event, `false` if there is none. Never waits |
| `void WaitForInput()` | Waits for a key or the mouse. Also returns after Ctrl+C |

After `WaitForInput()`, take keys and events until both return `false`. Otherwise it returns at once the next time.

## MOUSEEVENT

| Member | Meaning |
|---|---|
| `int iX`<br>`int iY` | Where the pointer is, on the screen. In a control: in that control |
| `int iWheel` | Steps of the wheel since the last event. Negative is away from the user |
| `ushort uButtons` | The buttons that are down: `MOUSEBUTTON_LEFT` (1), `MOUSEBUTTON_RIGHT` (2), `MOUSEBUTTON_MIDDLE` (4) |
| `ushort uChanged` | The buttons that were just pressed or released. 0 if it only moved |
| `ushort uModifiers` | `KEYMOD_*` that were down |
| `ushort uReserved` | Not used |

A press is `(uChanged & uButtons & MOUSEBUTTON_LEFT)`, a release is `(uChanged & ~uButtons & MOUSEBUTTON_LEFT)`.

## Pointer shapes

The pointer of a form changes by itself: an I-beam over text, a double arrow over the frame of a form, a divider over a splitter or the line between
two columns, a hand over a link, and what a drop does while something is dragged. A control of your own uses [`SetPointer()` or `PointerAt()`](../Controls/Control.md).
Without forms, the pointer is the arrow.

| Shape | Value | File | Where the forms use it |
|---|---|---|---|
| `POINTER_ARROW` | 0 | `Arrow.cur` | Everywhere else |
| `POINTER_IBEAM` | 1 | `IBeam.cur` | `TextBox`, `TextEditor`, `ScintillaEditor` |
| `POINTER_HAND` | 2 | `Hand.cur` | Links in MarkDown |
| `POINTER_BUSY` | 3 | `Busy.cur` | [`Form::SetBusy()`](../Forms/Form.md) |
| `POINTER_WORKING` | 4 | `Working.cur` | Only when you set it |
| `POINTER_SIZEWE` | 5 | `SizeWE.cur` | Frames |
| `POINTER_SIZENS` | 6 | `SizeNS.cur` | Frames |
| `POINTER_SIZENWSE` | 7 | `SizeNWSE.cur` | Corners of a frame |
| `POINTER_SIZENESW` | 8 | `SizeNESW.cur` | Corners of a frame |
| `POINTER_MOVE` | 9 | `Move.cur` | Only when you set it |
| `POINTER_NOTALLOWED` | 10 | `NotAllowed.cur` | A drag over something that does not take it |
| `POINTER_CROSS` | 11 | `Cross.cur` | The line, rectangle and ellipse of Paint |
| `POINTER_HELP` | 12 | `Help.cur` | Only when you set it |
| `POINTER_UP` | 13 | `Up.cur` | Only when you set it |
| `POINTER_PENCIL` | 14 | `Pencil.cur` | The pencil of Paint |
| `POINTER_FILL` | 15 | `Fill.cur` | Fill in Paint |
| `POINTER_DROPPER` | 16 | `Dropper.cur` | The color picker of Paint |
| `POINTER_ERASER` | 17 | `Eraser.cur` | The eraser of Paint |
| `POINTER_GRAB` | 18 | `GrabOpen.cur` | A picture that can be dragged around, as in ImageView |
| `POINTER_GRABBING` | 19 | `GrabClosed.cur` | The same, while it is dragged |
| `POINTER_ZOOMIN` | 20 | `ZoomIn.cur` | Only when you set it |
| `POINTER_ZOOMOUT` | 21 | `ZoomOut.cur` | Only when you set it |
| `POINTER_SPLITCOLUMN` | 22 | `SplitColumn.cur` | The lines between columns, upright splitters |
| `POINTER_SPLITROW` | 23 | `SplitRow.cur` | Level splitters |
| `POINTER_DRAGCOPY` | 24 | `DragCopy.cur` | A drag that copies |
| `POINTER_DRAGLINK` | 25 | `DragLink.cur` | A drag that opens something |

The shapes are in the kernel. To replace some, put `.cur` files with the names above in a directory, and choose it on the *Mouse* tab of
[Preferences](../Guide/Desktop.md#preferences), or with [`pointers`](Preferences.md). A file can be up to 32 x 32 pixels, with 1, 4, 8, 24 or 32 bits.
Pictures stored as PNG are not read. A shape without a usable file stays the one of the kernel. A Remote Desktop client shows its own arrow, and gets these pictures for the other shapes.

## Looking around

For games where the mouse turns the player: it can move on and on, without an edge of the screen.

| Member | What it does |
|---|---|
| `bool Mouse::Capture()` | Hides the pointer, which stays where it is. `false` if there is no mouse, or another application has the keyboard |
| `bool Mouse::GetMotion(MOUSEMOTION *pOut)` | How far it moved since the last time, as `iX` and `iY` of a `MOUSEMOTION`. `false` when it is not captured any more |
| `void Mouse::Release()` | Displays the pointer again |

A mouse that only sends positions, like in a generation 2 machine of Hyper-V, stops at the edge of the screen. There the movement goes on by itself,
until the mouse moves back.

It also ends when another form or console gets the keyboard, and with the application. Clicks still come, to the active form. In a form,
[GameView](../Libraries/Game.md#gameview) does all of this. Another control calls `Form::SetMouseOwner(this)` too, to get the clicks wherever
the hidden pointer is.
