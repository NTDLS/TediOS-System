# ScintillaEditor

`Scintilla/ScintillaEditor.h`, in a library of its own. An editor for source code: [Scintilla](https://www.scintilla.org/), which many editors on
other systems use too, as a control. It has colors for more than a hundred languages, folding, several cursors, marks, lists of words and call tips.

[TextEditor](TextEditor.md) is the small one, for plain text. An application that only needs that should not use this one: the library is almost 6 MB.

Name `Forms Imaging Scintilla` in the [project](../Guide/Building.md#the-project-of-an-application). Add `Fonts` to use `SetFont()`.

## Example

```cpp
#include "Common/STDLib.H"
#include "Common/Forms/Forms.h"
#include "Common/Scintilla/ScintillaEditor.h"

class CodeForm : public Form {
public:
	CodeForm(void)
	{
		this->SetText("ScintillaEditor");
		this->SetClientSize(480, 240);
		this->Editor.SetBounds(0, 0, 480, 240);
		this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Editor.SetLanguage("cpp");
		this->Editor.SetLineNumbers(true);
		const char *sText = "//An example.\nint main(void)\n{\n\treturn 0;\n}\n";
		this->Editor.LoadText(sText, strlen(sText));
		this->Add(&this->Editor);
	}

private:
	ScintillaEditor Editor;
};

extern "C" int ApplicationMain(void)
{
	if(!Application::Initialize())
	{
		return 1;
	}
	CodeForm *pMain = new CodeForm();
	const int iResult = Application::Run(pMain);
	delete pMain;
	return iResult;
}
```

## Text

A position is a byte from the start of the text. Lines and columns are from 0.

| Member | What it does |
|---|---|
| `bool LoadText(const char *pText, long iLength)` | Replaces the text, and forgets the steps to undo. `false` without memory |
| `bool LoadFile(const char *sPath, uint uMaxSize, char *sWhy)`<br>`bool SaveFile(const char *sPath, char *sWhy)` | The same with a file. `false` if it did not work, with the reason in `sWhy`, like [TextFile](TextEditor.md#textfile) |
| `char *Text(long *pLength = NULL)`<br>`char *SelectedText(long *pLength = NULL)` | A copy, with a zero at the end. Free it with `free()` |
| `long Length()`<br>`int LineCount()` | How long it is |
| `void InsertText(const char *sText)` | In place of the selection. A `\n` becomes the line break that the text has |
| `bool IsModified()`<br>`void SetSaved()` | Whether it is as it was saved. Undo can make it so again |
| `long CursorPosition()`<br>`int CursorLine()`<br>`int CursorColumn()` | Where the cursor is. The column is the one on the screen, with the tabs |
| `void Select(long iStart, long iEnd)`<br>`void SelectAll()`<br>`bool HasSelection()` | The selection. The cursor is at its end |
| `void GoToLine(int iLine)` | Opens the folds that the line is in, and scrolls it to the middle |
| `bool IsLineVisible(int iLine)` | Whether it can be seen without scrolling |
| `bool Overwrite()` | Typing replaces what is after the cursor. The Insert key changes it |
| `void Undo()`<br>`void Redo()`<br>`bool CanUndo()`<br>`bool CanRedo()` | |
| `void Cut()`<br>`void Copy()`<br>`void Paste()`<br>`bool CanCut()`<br>`bool CanCopy()`<br>`bool CanPaste()` | |
| `bool Find(const char *sText, bool *pWrapped, uint uFlags = 0)` | Selects the next one, with the `FIND_*` flags of [TextEditor](TextEditor.md). `*pWrapped` is `true` when it started again at the other end |
| `int ReplaceAll(const char *sFind, const char *sReplace, uint uFlags = 0)` | Returns how many. One step to undo |
| `void SetReadOnly(bool bReadOnly)`<br>`bool ReadOnly()` | The user can not change it. `LoadText()` still can |

The text has code page 437, like everywhere in TediOS. For UTF-8, call `Send(SCI_SETCODEPAGE, SC_CP_UTF8)` before `LoadText()`. Characters that are not
in the font are not displayed right, but they stay as they are.

## Languages and colors

| Member | What it does |
|---|---|
| `bool SetLanguage(const char *sName)` | One of the names below, or of any lexer of Lexilla. `NULL` for none. `false` when there is no such language |
| `static const char *LanguageOfFile(const char *sFileName)` | The name for a file by its extension, or a name like `Makefile` or `CMakeLists.txt`. `NULL` if it is not known. Static |
| `void SetKeywords(int iList, const char *sWords)` | With spaces between the words. The lists differ between the languages |
| `void SetLineNumbers(bool bShow)`<br>`bool LineNumbers()` | |
| `void SetFolding(bool bShow)`<br>`bool Folding()` | Boxes at the left of the text, that close and open a block. `false` at first. Going to a line in a closed block opens it |
| `void SetCursorLine(bool bShow)` | The line with the cursor has a color of its own, as at first |
| `void SetFont(const Font *pFont)` | `NULL`, as at first, is the font of the user if it has a fixed width, or else the one of the BIOS |
| `void SetStyleColors(int iStyle, uint uFore, uint uBack = COLOR_CONTENT)`<br>`void SetStyleBold(int iStyle, bool bBold)` | Another look for one style, until the next `SetLanguage()`. `SCE_*` of `Scintilla/Original/lexilla/include/SciLexer.h`, or `STYLE_*` |

These have keywords: `cpp`, `csharp`, `java`, `javascript`, `json`, `sql`, `markdown`, `yaml`, `html`, `xml`, `css`, `scss`, `less`, `python`, `lua`,
`rust`, `bash`, `batch`, `asm` (NASM), `gas` (the assembler of GNU), `makefile`, `diff`, `ini`, `toml`, `powershell`, `cmake`, `docker`, `registry`, `resource` (`.rc`), `linker` (`.ld`),
`go`, `kotlin`, `swift`, `php`, `perl`, `ruby`, `vb`, `pascal`, `fsharp`, `dart`, `zig`, `r`, `tcl`, `latex`, `shader` (GLSL and HLSL) and `protobuf`. The colors are those of the [theme](../Forms/README.md), and change with it.

## Marks

Bookmarks, errors and what a debugger needs, at the left of the lines:

| Member | What it does |
|---|---|
| `void SetMarks(bool bShow)` | Room for them. `false` by default |
| `void SetMark(int iLine, uint uMarks)`<br>`uint Mark(int iLine)` | All marks of this line, added together. 0 for none |
| `void ClearMarks(uint uMarks)` | These, of all lines |
| `int FindMark(int iLine, uint uMarks, bool bForward = true)` | The first line with one of these, from this line on. -1 if there is none |

| Mark | What it looks like |
|---|---|
| `LINEMARK_BOOKMARK` | A blue ribbon |
| `LINEMARK_WARNING`, `LINEMARK_ERROR` | A yellow or a red bar |
| `LINEMARK_BREAKPOINT` | A red circle |
| `LINEMARK_CURRENT`, `LINEMARK_CALLER` | A yellow or a green arrow, and the line has a color too |

A mark moves with its line. `LoadText()` and `LoadFile()` remove all of them. They are the markers 0 to 7 of Scintilla, so use others for your own.

## Squiggles

A wavy line under a part of the text, with a reason. Visual Dev displays [errors](../Guide/VisualDev.md#errors-while-typing) with it:

| Member | What it does |
|---|---|
| `void AddSquiggle(SQUIGGLE eKind, long iStart, long iLength, const char *sText, const char *sNote = NULL)` | `SQUIGGLE_ERROR` is red, `SQUIGGLE_WARNING` yellow. `sNote` is displayed under the text, in gray. The editor copies both |
| `void ClearSquiggles()` | Removes all of them |
| `const char *SquiggleText(long iPosition)` | The text of the one at this character, or `NULL`. An error comes before a warning |

The text is displayed when the mouse rests on it, and closes with the next key or when the mouse leaves it. A squiggle moves with its text, and `LoadText()` and `LoadFile()` remove
all of them. Where two of the same kind overlap, only the later one is there. They are the indicators 30 and 31 of Scintilla, so use others for your own.

## A tip

A text under the mouse, about what is there. The editor says when the mouse rests on something, and the application decides what to display:

| Member | What it does |
|---|---|
| `MouseRested` | Raised when the mouse rests on a character without a squiggle. Not while there is a list to choose from |
| `long RestPosition()` | That character, or -1 when the mouse has moved on or a key was pressed. Look at it again when the answer took some time |
| `void ShowTip(const EDITORHINT *pTip, long iStart, long iLength)` | Displays an `EDITORHINT` under these characters, until the mouse leaves them or the next key. The editor copies the texts |
| `void ShowTip(Control *pControl, long iStart, long iLength)` | Displays a control of the application in place of a text |
| `void PlaceTip()` | After the control got another size |
| `bool HasTip(Control *pControl)` | This control is displayed now |
| `void HideTip()` | Closes it, also the text of a squiggle |
| `Rect TipArea()` | Where a tip or the text of a squiggle is, in the form. Empty without one |

Visual Dev displays [what a name is](../Guide/VisualDev.md#descriptions-at-the-mouse) that way.

A control is for more than a text: the user can move the mouse to it and click in it. It stays while the mouse is on it or on the characters, and while something in it has the focus.
A key in the editor, or a click there, closes it. It is on the form as long as it is displayed, and still belongs to the application. Set its size before `ShowTip()`: it gets less when
the form has no room for that. The [values](../Guide/VisualDev.md#values) of Visual Dev are such a control, a [TreeList](TreeList.md).

## A link

| Member | What it does |
|---|---|
| `void SetLink(long iStart, long iLength)`<br>`bool HasLink()` | The link. There only is one, and it moves with the text. An `iLength` of 0 removes it. It uses the indicator 29 of Scintilla |
| `long PositionAt(int iX, int iY)` | The character at a place of the control, or -1. A `MOUSEEVENT` has the place |

`SetLink(iStart, iLength)` makes a part of the text look like a link, until `SetLink(0, 0)`. `HasLink()` says if there is one. `PositionAt(iX, iY)` returns the character at a place
of the control, like that of a `MOUSEEVENT`, or -1. An application that overrides `OnMouseMove()` and `OnMouseDown()` can decide with these what is a link, and what a click
does. Visual Dev goes to [definitions](../Guide/VisualDev.md#going-to-a-definition) that way. It is the indicator 29 of Scintilla.

## Choices

A list under the cursor to choose from, while the user still types:

| Member | What it does |
|---|---|
| `void ShowChoices(const EDITORCHOICE *pChoices, int iCount, int iEntered)` | Displays them, in this order, with the first one selected. `iEntered` characters before the cursor belong to the word. 0 for `iCount` closes the list |
| `void HideChoices()`<br>`bool HasChoices()` | Closes it, and whether it is there |
| `void SetChoiceKeys(const char *sKeys)` | Characters that choose too, and are typed after it, like `"(.;"`. None by default |
| `int Choice()` | The index of the selected one, or -1. During `Chosen`: that one |
| `char ChoiceKey()` | During `Chosen`: the character of `SetChoiceKeys()`, or 0 |

| Member of `EDITORCHOICE` | Meaning |
|---|---|
| `const char *sText` | What is displayed, and entered |
| `const char *sDetail` | At the right, in gray. `NULL` for none |
| `const Image *pImage` | At the left, `ICONS_SMALL` (16) pixels, like one of the [resources](../Guide/Resources.md). `NULL` for none. It must stay as long as the list |

The list copies the texts.

The arrow keys select, and Enter, Tab or a double click raises `Chosen`. **Its handler changes the text**: the editor does not. The list stays while the user types letters, digits and
`_`, and does not change by itself: call `ShowChoices()` again, with what still fits. Other keys close it. Visual Dev [completes code](../Guide/VisualDev.md#completing-code) with it.

For a list that needs none of this, `SCI_AUTOCSHOW` is [simpler](#everything-else). It uses the same settings, so use one of both in an editor.

## Hint

A text over a line, while the user types there. Visual Dev displays the [parameters](../Guide/VisualDev.md#parameters) of a function with it:

| Member | What it does |
|---|---|
| `void ShowHint(const EDITORHINT *pHint, long iPosition)` | Displays it over the line with this position, starting there. Again for another text |
| `void HideHint()`<br>`bool HasHint()` | Closes it, and whether it is there |
| `Rect HintArea()` | Where it is in the form. Empty without one, or when its place can not be seen |

| Member of `EDITORHINT` | Meaning |
|---|---|
| `const char *sText` | The text |
| `int iMarked`<br>`int iMarkedLength` | The characters of it that have a color, like the parameter that is typed. 0 for `iMarkedLength` is none |
| `const char *sNote` | Under it, in gray. `NULL` for none |

The editor copies the texts.

It wraps, moves with the text, and is under the line with the cursor when there is no room over it. Esc closes it, and so does another control that gets the focus.
[Choices](#choices) can be there at the same time. The call tip of Scintilla, `SCI_CALLTIPSHOW`, can not: it closes them.

## Events

| Member | During which event |
|---|---|
| `char TypedCharacter()` | `Changed` and `Typed`: the character, 0 when the text was changed in another way |
| `int ClickedLine()` | `MarkClicked`: the line, from 0 |
| `const SCNotification *Notification()` | `Notified`: what Scintilla tells |

| Event | When |
|---|---|
| `CursorMoved` | The cursor or the selection, or whether typing overwrites |
| `Changed` | The text, or whether it is modified |
| `Typed` | A character, after `Changed`. During both, `TypedCharacter()` has it. It is 0 when the text was changed in another way |
| `Chosen` | One of the [choices](#choices): `Choice()` |
| `HintClicked` | A click on the [hint](#hint) |
| `MarkClicked` | A click where the marks are, at the left of the line `ClickedLine()` |
| `Notified` | Everything that Scintilla tells: `Notification()` has it, with the `SCN_*` in `nmhdr.code`. The text can not be changed in this one |

All but the last come when Scintilla is done, so the handler can do everything.

Enter gives the new line the indentation of the one before. Override `IndentLine()` to change that, like Visual Dev does after a `{`.

## Everything else

| Member | What it does |
|---|---|
| `long Send(uint uMessage, size_t uFirst = 0, long iSecond = 0)`<br>`long Send(uint uMessage, size_t uFirst, int iSecond)`<br>`long Send(uint uMessage, size_t uFirst, const char *sSecond)` | Sends a message of Scintilla, `SCI_*`, and returns its result. All other functions do that too |

`Send(uMessage, uFirst, iSecond)` sends a message of Scintilla. They are in `Scintilla/Original/scintilla/include/Scintilla.h`, and
[its documentation](https://www.scintilla.org/ScintillaDoc.html) says what they do:

```cpp
this->Editor.Send(SCI_SETWRAPMODE, SC_WRAP_WORD);
this->Editor.Send(SCI_SETMULTIPLESELECTION, true);				//Ctrl and a click for another cursor.
this->Editor.Send(SCI_AUTOCSHOW, 3, "print printf private");	//A list of words. 3 letters are there already.
this->Editor.Send(SCI_CALLTIPSHOW, this->Editor.CursorPosition(), "int abs(int iValue)");
```

`Source\TestApps\EditorTest` has examples of folding, a list of words, a call tip and an indicator of its own. SQL Studio, MarkDown and Visual Dev use the control too.

What differs from other systems:

- Lists of words and call tips are controls of the form, so they can not be larger than it.
- Text can be dragged in the editor, but not to another control or application.
- In SQL, names like `[this]` and parameters like `:this` have no color of their own. In Markdown, comments and addresses without a link have none.
- There are no bidirectional text and no input methods.
- A color of Scintilla is `0xBBGGRR`, but `SetStyleColors()` has those of TediOS.

| Constant | Value | Meaning |
|---|---|---|
| `SCINTILLA_STYLES` | 256 | Styles that a text can have |
| `LINEMARK_COUNT` | 6 | The kinds of [marks](#marks) |
| `SQUIGGLE_COUNT` | 2 | The kinds of [squiggles](#squiggles) |

## Keys

Those of [TextEditor](TextEditor.md), and these:

| Key | What it does |
|---|---|
| Alt+Shift and an arrow, Alt and the mouse | Selects a rectangle |
| Ctrl and `+`, `-` or `/` of the number block, Ctrl and the wheel | Zooms in, out, or back to 100% |
| Tab, Shift+Tab | With several lines selected: more or less indentation |
| Ctrl+D | The line again, under it |
| Ctrl+L, Ctrl+T | Cuts the line, or swaps it with the one above |
| Ctrl+Left, Ctrl+Right | To the previous or next word |

## How it is made

Scintilla is C++20 with exceptions and the C++ library. All of that stays in `SCINTILLA.BXL`: `Bridge.h` divides the control, which is like the rest
of the Forms library, from the engine. `README.txt` in `Source\Common\Scintilla` says what each file is, and how to update it.

`\apps\editortest\editortest /test` tests it, and writes the result to `Apps\EditorTest\Results.txt`. Without `/test` it is for trying it by hand.

## From Control

`ScintillaEditor` is a [Control](Control.md), so it also has these. The links say what they do.

| For | Members |
|---|---|
| [Text, not displayed by this control](Control.md#state) | `SetText(sText)` |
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
| `const char *TypeName()` | `"ScintillaEditor"`, for the form [as text](../Forms/FormDescription.md) |
