# AnimationView

`Forms/AnimationView.h`. Plays an animation from a picture that has its frames side by side, in the middle of the control. It runs from the
start, over and over. Everything of [Control](Control.md) works on it.

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Resources.h"

class AnimationForm : public Form {
public:
	AnimationForm(void)
	{
		this->SetText("AnimationView");
		this->SetClientSize(200, 100);

		this->Busy.SetBounds(68, 18, 64, 64);
		this->Busy.SetImage(Resources::Computer.GetImage());	//One square frame: a picture with more of them moves.
		this->Add(&this->Busy);
	}

private:
	AnimationView Busy;
};
```

## Functions

| Function | What it does |
|---|---|
| `SetImage(pImage)` | All frames. Not owned: it has to stay. It starts at the first one. `NULL` for none |
| `SetFrameWidth(iWidth)` | The width of one frame. 0, the default, is as wide as the picture is high |
| `FrameWidth()` | The width that is used, 0 without a picture |
| `SetInterval(uMilliseconds)` | The time between two frames, 100 by default |
| `Interval()` | That time |
| `SetRunning(bRunning)` | `false` keeps the frame that it is at. `true` by default |
| `Running()` | Whether it runs |

## In Visual Dev

It is in the toolbox of the forms designer, with the properties `Image` or `Icon`, `FrameWidth`, `Interval` and `Running`. The designer
displays the first frame and does not play it.
