# TextEditor and TextDocument

`Forms/TextEditor.h` and `Forms/TextDocument.h`. Text of many lines, with a cursor, a selection, scroll bars, undo and redo, line
numbers, find and replace, and a clipboard. Notepad is this control with a menu. Everything of [Control](Control.md) works on it, but
the text is not `Text()`: use `LoadText()` and `Document()`. For source code, with colors and marks, there is [ScintillaEditor](ScintillaEditor.md).

## Example

```cpp
#include "Common/Forms/Forms.h"
#include "Common/STDLib.H"

class EditorForm : public Form {
public:
	EditorForm(void)
	{
		this->SetText("TextEditor");
		this->SetClientSize(480, 300);

		ContextMenu *pEdit = this->Menu.Add("&Edit");
		this->pUndo = pEdit->Add("&Undo", this, &EditorForm::OnUndo);
		this->pPaste = pEdit->Add("&Paste", this, &EditorForm::OnPaste);
		pEdit->AddSeparator();
		pEdit->Add("&Find...", this, &EditorForm::OnFind)->SetShortcut(KEY_F, KEYMOD_CTRL);
		pEdit->Opening.Add(this, &EditorForm::OnOpening);
		this->SetMainMenu(&this->Menu);

		const Rect rContent = this->ContentRect();
		this->Editor.SetBounds(rContent.iX, rContent.iY, rContent.iWidth, rContent.iHeight);
		this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
		this->Editor.SetLineNumbers(true);
		this->Editor.Changed.Add(this, &EditorForm::OnChanged);
		this->Add(&this->Editor);

		const char *sText = "First line\nSecond line\n";
		this->Editor.LoadText(sText, strlen(sText));
	}

private:
	void OnOpening(Component *pSender)
	{
		this->pUndo->SetEnabled(this->Editor.CanUndo());
		this->pPaste->SetEnabled(this->Editor.CanPaste());
	}

	void OnUndo(Component *pSender) { this->Editor.Undo(); }
	void OnPaste(Component *pSender) { this->Editor.Paste(); }

	void OnFind(Component *pSender)
	{
		char sFind[64] = "";
		bool bWrapped;
		if(InputBox::Show(this, "Find", "Text to find:", sFind, sizeof(sFind)) && !this->Editor.Find(sFind, &bWrapped))
		{
			MessageBox::Show(this, "It was not found.", "Find", MB_OK, ICON_INFORMATION);
		}
	}

	void OnChanged(Component *pSender)
	{
		this->SetText(this->Editor.IsModified() ? "TextEditor *" : "TextEditor");
	}

	MainMenu Menu;
	TextEditor Editor;
	MenuItem *pUndo;
	MenuItem *pPaste;
};

extern "C" int ApplicationMain(void)
{
	EditorForm Main;
	return Application::Run(&Main);
}
```

## TextEditor

### The text

| Member | What it does |
|---|---|
| `bool LoadText(const char *pText, int iLength)` | Replaces everything, and forgets the steps to undo. `false` without memory |
| `TextDocument *Document()` | The [TextDocument](#textdocument) with the lines |
| `bool IsModified()`<br>`void SetSaved()` | Whether it changed since it was loaded, or since `SetSaved()`. Undoing back to that point makes it unmodified again |

### Cursor and selection

| Member | What it does |
|---|---|
| `TEXTPOS CursorPosition()` | A `TEXTPOS`, with `iLine` and `iColumn` from 0 |
| `bool HasSelection()`<br>`void SelectAll()` | The selection |
| `void Select(TEXTPOS Start, TEXTPOS End)`<br>`TEXTPOS SelectionStart()` | Selects from one `TEXTPOS` to another, and scrolls there. The start is the cursor when nothing is selected |
| `char *SelectedText(int *pLength)` | A copy of it, with a null at the end. `NULL` without a selection or memory. Free it with `free()` |
| `void GoToLine(int iLine)` | Goes to a line, counted from 1, and puts it in the middle |

### Changes

| Member | What it does |
|---|---|
| `void Undo()`<br>`void Redo()`<br>`bool CanUndo()`<br>`bool CanRedo()` | One step at a time. Typing a word is one step |
| `void Cut()`<br>`void Copy()`<br>`void Paste()`<br>`void Delete()` | `Delete()` removes the selection, or the character after the cursor |
| `bool CanCut()`<br>`bool CanCopy()`<br>`bool CanPaste()` | Whether that would do something. The [clipboard](../API/Clipboard.md) is that of all applications |
| `void InsertText(const char *sText)` | Puts it in place of the selection, as if it was pasted |
| `bool Find(const char *sText, bool *pWrapped, uint uFlags = 0)` | Finds the text after the selection, and selects it. `bWrapped`: it started again at the top. `false` if it is not there. `uFlags`: `FIND_CASE`, capitals matter; `FIND_WORD`, not a part of a longer word; `FIND_UP`, backwards. 0 by default |
| `int ReplaceAll(const char *sFind, const char *sReplace, uint uFlags = 0)` | Returns how many. One step to undo |

### Looks

| Member | What it does |
|---|---|
| `void SetReadOnly(bool bReadOnly)`<br>`bool ReadOnly()` | The user can select and copy, but not change the text. Tab goes to the next control then. `false` by default |
| `void SetOverwrite(bool bOverwrite)`<br>`bool Overwrite()` | Typing replaces the characters after the cursor. `false` by default |
| `bool SetFont(const Font *pFont)`<br>`const Font *TextFont()` | A [font](../Libraries/Fonts.md) with a fixed width. `false` for another one. `NULL`, the default, is the font of all forms if that has a fixed width, or else the one of the BIOS |
| `void SetLineNumbers(bool bShow)`<br>`bool LineNumbers()` | Numbers at the left. `false` by default |

### Events

| Event | When |
|---|---|
| `CursorMoved` | The cursor or the selection changed |
| `Changed` | The text changed, or whether it is modified |

### Keys and mouse

| Input | What it does |
|---|---|
| The arrows, Page Up, Page Down | Move the cursor |
| Home | The start of the text of the line, and then the start of the line |
| End | The end of the line |
| Ctrl+Left, Ctrl+Right | By a word |
| Ctrl+Up, Ctrl+Down | Scroll, the cursor stays |
| Ctrl+Home, Ctrl+End | The start and the end of the text |
| Shift with any of these | Selects |
| Ctrl+A | Selects all |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+X or Shift+Delete | Cut |
| Ctrl+C or Ctrl+Insert | Copy |
| A right click | A menu to cut, copy and paste, unless `SetContextMenu()` was called |
| Ctrl+V or Shift+Insert | Paste |
| Insert | Overwrite on or off |
| Tab, Shift+Tab | With lines selected: indents them, or takes an indent away. Tab without a selection types one |
| Escape | Removes the selection. Without one, the key goes to the form |
| A click, dragging, a double click | Places the cursor, selects, selects a word |
| The wheel | Scrolls [`wheelLines`](../API/Preferences.md), 3 by default |

Tab does not go to the next control here.

### Defaults

320 x 200 pixels, a tab stop, `COLOR_CONTENT`.

### Constants

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `TEXTEDITOR_TAB_SIZE` | `TextEditor.h` | 4 | Columns from one tab stop to the next |
| `TEXT_MARGIN` | `TextEditor.cpp` | 4 | Pixels at the left of the text |
| `MAX_VISIBLE` | `TextEditor.cpp` | 512 | The most columns of one line that are drawn |
| `COLOR_GUTTER` | `TextEditor.cpp` | | Behind the line numbers |
| `LASTEDIT_*` | `TextEditor.cpp` | | What the last key did, so that typing a word is one step to undo |

## TextFile

`Forms/TextFile.h`, part of `Forms.h`. Loads a file into a `TextEditor`, and saves it. Notepad uses it.
[ScintillaEditor](ScintillaEditor.md) has `LoadFile()` and `SaveFile()` instead.

```cpp
char sWhy[TEXTFILE_WHY_SIZE];
if(!TextFile::Load(&this->Editor, "C:\\Notes.txt", 8 * 1024 * 1024, sWhy))
{
	MessageBox::Show(this, sWhy, "Open", MB_OK, ICON_ERROR);
}
```

| Function | What it does |
|---|---|
| `bool Load(TextEditor *pEditor, const char *sPath, uint uMaxSize, char *sWhy)` | Replaces the text. `false` if the file can not be read or is larger, with the reason in `sWhy` |
| `bool Save(TextEditor *pEditor, const char *sPath, char *sWhy, uint *pBytes = NULL)` | Writes the text with the line breaks that the file had, and the text is not modified anymore. The size is optional |
| `char *Read(const char *sPath, uint uMaxSize, uint *pLength, char *sWhy)` | The same without an editor: returns the whole file, free it with `free()`, or `NULL` |
| `bool Write(const char *sPath, const char *pText, uint uLength, char *sWhy)` | Writes a text as it is |

`Save()` and `Write()` write a temporary file first, so that the old one is not lost, see [Files](../API/Files.md#saving-without-losing-the-old-file).
After a `Load()` that failed, the editor has its old text. Only without memory it is empty: do not save that in place of the old file.

`TEXTFILE_WHY_SIZE` is the room for a reason, with the path in it.

## TextDocument

The text without the control: a list of lines, with undo and redo. Get it with `TextEditor::Document()`. A position is a `TEXTPOS`: a
line and a byte in that line, both from 0. Lines do not include their line break. Text that goes in or comes out has `\n` between lines.

### Members

| Member | What it does |
|---|---|
| `bool Initialize()`<br>`void Destroy()` | Only for a document without a `TextEditor`: call the first before anything else, and the second at the end |
| `bool SetText(const char *pText, int iLength)` | Replaces everything, and forgets the steps to undo |
| `bool UsesCRLF()` | The text that was loaded had `\r\n` at the end of its lines |
| `int LineCount()`<br>`const char *LineText(int iLine)`<br>`int LineLength(int iLine)` | The lines. There is always at least one |
| `TEXTPOS Clamp(TEXTPOS Pos)` | The nearest position that exists |
| `static int Compare(TEXTPOS A, TEXTPOS B)` | Static: less than 0, 0 or more than 0, like `strcmp()` |
| `static bool IsWordChar(char cChar)` | A letter, a digit or `_`: what a double click selects |
| `void BeginGroup()` | Starts an action: all changes until the next `BeginGroup()` are undone at once |
| `bool Insert(TEXTPOS At, const char *pText, int iLength, TEXTPOS *pEnd, MERGEKIND Merge = MERGE_NONE)` | Inserts text, and says where it ends |
| `bool Delete(TEXTPOS Start, TEXTPOS End, MERGEKIND Merge = MERGE_NONE)` | Deletes from one position to another |
| `char *GetText(TEXTPOS Start, TEXTPOS End, int *pLength)` | A copy of that part, `NULL` without memory. Free it with `free()` |
| `bool CanUndo()`<br>`bool CanRedo()`<br>`bool Undo(TEXTPOS *pCursor)`<br>`bool Redo(TEXTPOS *pCursor)` | The steps. `Cursor` gets the place of the change |
| `bool IsModified()`<br>`void SetSaved()` | As in `TextEditor` |
| `bool Find(const char *sText, TEXTPOS From, TEXTPOS *pStart, TEXTPOS *pEnd, bool *pWrapped, uint uFlags = 0)` | Finds a text in one line, from a position. The flags are those of the editor |

After changing the document of a `TextEditor` directly, the control does not know it. Use the functions of the control for that.

### Merging

How a change can become part of the last step to undo, instead of a new one:

| Constant | When it merges |
|---|---|
| `MERGE_NONE` | Never. The default |
| `MERGE_TYPING` | Text inserted right after the last inserted text |
| `MERGE_BACKSPACE` | Text deleted right before the last deleted text |
| `MERGE_DELETE` | Text deleted at the same place as the last deleted text |

### Types and constants

| Member of `TEXTPOS` | Meaning |
|---|---|
| `int iLine` | From 0 |
| `int iColumn` | The byte in the line, from 0. A tab is one here, and up to four on the screen |

| Member of `TEXTLINE`: a line, as the document keeps it | Meaning |
|---|---|
| `char *pText`<br>`int iLength`<br>`int iCapacity` | The text, its length, and how much room there is |

| Member of `UNDOSTEP`: a step to undo, as the document keeps it | Meaning |
|---|---|
| `bool bInsert` | The text was inserted at `Start`. Otherwise it was deleted from there |
| `TEXTPOS Start`<br>`TEXTPOS End` | Where it is. `End` is the end of the text while it is in the document |
| `char *pText`<br>`int iLength` | The text |
| `uint uGroup` | Steps with the same number are undone at once |
| `uint uId` | Tells if the document is still as it was saved |

| Name | Meaning |
|---|---|
| `MAX_UNDO_STEPS` (2000) | The most steps. The oldest ones are forgotten |
| `NO_SAVED_STATE` | In `TextDocument.cpp`: the saved text can not be reached any more with undo and redo |

## From Control

`TextEditor` is a [Control](Control.md), so it also has these. The links say what they do.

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
| `const char *TypeName()` | `"TextEditor"`, for the form [as text](../Forms/FormDescription.md) |
