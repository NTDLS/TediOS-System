# FormDescription: a form as text

`Forms/FormDescription.h`. What is on a form as text, for somebody who does not look at pixels: a test, or a language model with [`mcpserv`](../Guide/McpServ.md). Every form of the library answers,
and an application does not have to do anything for it.

```
Form 0,0 400x300 active "Options"
	CheckBox 12,40 200x20 checked "Show hidden files"
	ListView 12,70 370x180 focused
		text 16,74 24x16 "Name"
		text 16,94 72x16 "Notes.txt"
	Button 300,260 80x26 disabled "OK"
```

There is a line for each control that can be seen, below its parent and with a tab more than that: the type, the position in the form, the size, its state, and its text. `text` is what the control
draws, if that is not just its own text. So this also works for a control that only one application has. In a text, `\n` is a line end, `\t` a tab, and `\"` and `\\` are these characters.

## Reading one

[`Desktop::Describe()`](../API/Desktop.md#desktop) does it for any form, also of another application:

```cpp
SYSFORMINFO Forms[32];
const uint uForms = Desktop::List(Forms, 32);
char *pText = (char *)malloc(65536);
if(uForms && pText && Desktop::Describe(Forms[0].uId, pText, 65536, 2000))
{
	printf("%s", pText);
}
free(pText);
```

The application of the form answers between two events. One that hangs does not: the result is 0 then.

## In a control of your own

Override `TypeName()`. Override `OnDescribe()` too if it has a state that others want to know:

```cpp
virtual const char *TypeName(void) { return "ClockFace"; }

virtual void OnDescribe(FormDescription *pOut)
{
	Control::OnDescribe(pOut);
	pOut->AddState("alarm at %u:%02u", this->uHour, this->uMinute);
}
```

| Member | What it does |
|---|---|
| `void SetText(const char *sText)` | The text of the control, `NULL` for none. It must stay until `OnDescribe()` has returned. `Control::OnDescribe()` sets `Text()` |
| `void AddState(const char *sFormat, ...)` | A word or a few, like `checked` |
| `void AddPart(const Rect &rArea, const char *sText)` | Something to click in the control that has no text, like a picture of a [ToolBar](../Controls/ToolBar.md). The position is in the control |

What is typed into a `TextBox` for a password is not in it.

## For the library

| Member | What it does |
|---|---|
| `static void Answer(Form *pForm, uint uId)` | After `FORMEVENT_DESCRIBE` |
| `void OnText(const Rect &rText, const Rect &rClip, const char *sText, uint uLength)` | A [Painter](Painter.md) draws this. Each control is painted once without a visible result, only to get its text |
