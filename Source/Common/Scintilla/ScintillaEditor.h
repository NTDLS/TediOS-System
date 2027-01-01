////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_SCINTILLAEDITOR_H_
#define _SCINTILLA_SCINTILLAEDITOR_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ScintillaEditor: Scintilla as a control, an editor for source code. It gives the parts of the text colors, for more than a hundred languages.

        class EditForm : public Form {
            ...
            this->Editor.SetBounds(0, 0, 640, 400);
            this->Editor.SetAnchor(ANCHOR_LEFT | ANCHOR_TOP | ANCHOR_RIGHT | ANCHOR_BOTTOM);
            this->Editor.SetLanguage("cpp");
            this->Editor.SetLineNumbers(true);
            this->Editor.LoadText(pText, iLength);
            this->Editor.Changed.Add(this, &EditForm::OnChanged);
            this->Add(&this->Editor);

    The functions here are for what most applications need. Scintilla does much more, like folding, marks, lists of words and more than one cursor. All of that
        is a message, see "Original/scintilla/include/Scintilla.h" and scintilla.org:

            this->Editor.Send(SCI_SETWRAPMODE, SC_WRAP_WORD);

    A position is a byte from the start of the text. Lines and columns are from 0.
    The text is UTF-8, like everywhere in TightOS.
    An application that uses it names the directory in its Build.bat: BuildApplication.bat "%~dp0" NAME Forms Imaging Scintilla
    Only the thread with the forms can use it.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Forms/Forms.h"
#include "Original/scintilla/include/Scintilla.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SCINTILLA_STYLES	256

//For SetMark(), at the left of a line. Several can be added together.
#define LINEMARK_BOOKMARK		0x0001	//A blue ribbon.
#define LINEMARK_WARNING		0x0002	//A yellow bar.
#define LINEMARK_ERROR			0x0004	//A red bar.
#define LINEMARK_BREAKPOINT		0x0008	//A red circle.
#define LINEMARK_CALLER			0x0010	//A green arrow, and the line has a color too: a call that has not returned.
#define LINEMARK_CURRENT		0x0020	//The same in yellow: where a debugger has stopped.
#define LINEMARK_COUNT			6

//For ShowChoices().
typedef struct _tag_Editor_Choice {
	const char *sText;
	const char *sDetail;	//At the right, in gray. NULL for none.
	const Image *pImage;	//At the left, ICONS_SMALL pixels. NULL for none. It must stay as long as the list.
} EDITORCHOICE;

//For ShowHint().
typedef struct _tag_Editor_Hint {
	const char *sText;
	int iMarked;			//The characters of it that have a color, like the parameter that is typed. 0 for iMarkedLength is none.
	int iMarkedLength;
	const char *sNote;		//Under it, in gray. NULL for none.
} EDITORHINT;

//For AddSquiggle().
enum SQUIGGLE {
	SQUIGGLE_WARNING = 0,	//Yellow, like the marks above.
	SQUIGGLE_ERROR,			//Red. It is drawn over a yellow one.
	SQUIGGLE_COUNT
};

class EditorEngine;
class ControlHost;
class HintPane;

class ScintillaEditor : public Control, public EditTarget {
public:
	virtual const char *TypeName(void) { return "ScintillaEditor"; }
	ScintillaEditor(void);
	virtual ~ScintillaEditor(void);

	//A message of Scintilla, SCI_*. The functions below send them too.
	long Send(uint uMessage, size_t uFirst = 0, long iSecond = 0);
	long Send(uint uMessage, size_t uFirst, int iSecond) { return this->Send(uMessage, uFirst, (long)iSecond); }
	long Send(uint uMessage, size_t uFirst, const char *sSecond) { return this->Send(uMessage, uFirst, (long)sSecond); }

	//Replaces the text, and forgets the steps to undo. New lines get the line breaks that this text has. False without memory: it is empty then.
	bool LoadText(const char *pText, long iLength);
	//The same with a file. sWhy, of TEXTFILE_WHY_SIZE, gets the reason if it did not work. See TextFile.h.
	bool LoadFile(const char *sPath, uint uMaxSize, char *sWhy);
	bool SaveFile(const char *sPath, char *sWhy);
	char *Text(long *pLength = NULL);			//With a zero at the end. Free it with free(). NULL without memory.
	long Length(void) { return this->Send(SCI_GETLENGTH); }
	int LineCount(void) { return (int)this->Send(SCI_GETLINECOUNT); }
	bool IsModified(void) { return this->Send(SCI_GETMODIFY) != 0; }
	void SetSaved(void) { this->Send(SCI_SETSAVEPOINT); }	//It is as on the disk now.

	long CursorPosition(void) { return this->Send(SCI_GETCURRENTPOS); }
	int CursorLine(void) { return (int)this->Send(SCI_LINEFROMPOSITION, this->CursorPosition()); }
	int CursorColumn(void) { return (int)this->Send(SCI_GETCOLUMN, this->CursorPosition()); }	//On the screen, with the tabs.
	bool HasSelection(void) { return !this->Send(SCI_GETSELECTIONEMPTY); }
	void Select(long iStart, long iEnd);		//And scrolls there. The cursor is at the end.
	char *SelectedText(long *pLength = NULL);	//Like Text().
	virtual void SelectAll(void) { this->Send(SCI_SELECTALL); }
	void GoToLine(int iLine);					//In the middle of the view.
	bool IsLineVisible(int iLine);				//Without scrolling.

	bool CanUndo(void) { return this->Send(SCI_CANUNDO) != 0; }
	bool CanRedo(void) { return this->Send(SCI_CANREDO) != 0; }
	void Undo(void) { this->Send(SCI_UNDO); }
	void Redo(void) { this->Send(SCI_REDO); }
	virtual bool CanCut(void) { return this->HasSelection() && !this->ReadOnly(); }
	virtual bool CanCopy(void) { return this->HasSelection(); }
	virtual bool CanPaste(void) { return this->Send(SCI_CANPASTE) != 0; }
	virtual void Cut(void) { this->Send(SCI_CUT); }
	virtual void Copy(void) { this->Send(SCI_COPY); }
	virtual void Paste(void) { this->Send(SCI_PASTE); }
	void InsertText(const char *sText);			//In place of the selection. A '\n' becomes the line break of this text.

	//Finds the text after the selection, or before it with FIND_UP, and selects it. pWrapped: it started again at the top, or at the end.
	//	uFlags: FIND_* of TextDocument.h.
	bool Find(const char *sText, bool *pWrapped, uint uFlags = 0);
	int ReplaceAll(const char *sFind, const char *sReplace, uint uFlags = 0);	//How many, one step to undo.

	void SetReadOnly(bool bReadOnly) { this->Send(SCI_SETREADONLY, bReadOnly); }
	bool ReadOnly(void) { return this->Send(SCI_GETREADONLY) != 0; }
	bool Overwrite(void) { return this->Send(SCI_GETOVERTYPE) != 0; }	//Typing replaces what is after the cursor. The Insert key changes it.
	void SetLineNumbers(bool bShow);
	bool LineNumbers(void) { return this->bLineNumbers; }
	void SetFolding(bool bShow);				//Boxes at the left of the text, that close and open what is between two braces, or whatever the language has.
	bool Folding(void) { return this->bFolding; }
	void SetCursorLine(bool bShow);				//The line with the cursor has a color of its own, as at first.

	//Marks at the left of the lines, like bookmarks and errors: LINEMARK_*. They move with their lines, and LoadText() removes them.
	//	They are the marks 0 to 7 of Scintilla.
	void SetMarks(bool bShow);
	uint Mark(int iLine);
	void SetMark(int iLine, uint uMarks);		//All that the line has from then on.
	void ClearMarks(uint uMarks);				//These, of all lines.
	int FindMark(int iLine, uint uMarks, bool bForward = true);	//The first line with one of these, from this line on. -1 if there is none.
	int ClickedLine(void) { return this->iClickedLine; }		//During MarkClicked.

	//A wavy line under a part of the text, like that of an error. sText is displayed when the mouse rests on it, with sNote under it in gray, or NULL.
	//	They move with their text, and LoadText() removes them. Where two of a kind overlap, there only is the later one. The texts are copied.
	//	These use the indicators 30 and 31 of Scintilla.
	void AddSquiggle(SQUIGGLE eKind, long iStart, long iLength, const char *sText, const char *sNote = NULL);
	void ClearSquiggles(void);
	const char *SquiggleText(long iPosition);	//Of the character there. NULL if it has none. An error comes before a warning.

	//Raised when the mouse rests on a character that has no squiggle, but not while there is a list to choose from. RestPosition() is that character. It is
	//	-1 again when the mouse has moved on, or with the next key: an answer that comes later is not wanted any more then.
	EventHandler MouseRested;
	long RestPosition(void) { return this->iRestPosition; }
	//A text under these characters, until the mouse leaves them, or the next key. Like that of a squiggle. The texts are copied.
	void ShowTip(const EDITORHINT *pTip, long iStart, long iLength);
	//A control in place of the text, for more than a text: the user can move the mouse to it, and click in it. It stays while the mouse is on it or on
	//	these characters, and while something in it has the focus. The control belongs to the application, and is on the form as long as it is displayed.
	//	Set its size before that. When it wants another one later, set that and call PlaceTip(). It gets less if the form has no room for that.
	void ShowTip(Control *pControl, long iStart, long iLength);
	void PlaceTip(void);
	bool HasTip(Control *pControl) { return pControl && this->pTipControl == pControl; }
	void HideTip(void);							//Also the text of a squiggle.
	Rect TipArea(void);							//Where one of both is, in the form. Empty without one.

	//A part of the text that looks like a link, for what a click does there. There only is one, and it moves with the text. 0 for iLength removes it.
	//	It uses the indicator 29 of Scintilla.
	void SetLink(long iStart, long iLength);
	bool HasLink(void) { return this->bLink; }
	long PositionAt(int iX, int iY);			//The character at this place of the control, or -1. A MOUSEEVENT has it.

	//A list under the cursor to choose from, while the user still types. The first one is selected. The arrow keys select another one, and Enter, Tab or
	//	a double click chooses it: then Chosen is raised, and its handler changes the text. Any key that is not a letter, a digit or a "_" closes it.
	//	iEntered: the characters before the cursor that the choice will replace. The list starts under the first one. The texts are copied.
	//	These use SCI_AUTOC*, and change its settings.
	void ShowChoices(const EDITORCHOICE *pChoices, int iCount, int iEntered);
	void HideChoices(void) { this->Send(SCI_AUTOCCANCEL); }
	bool HasChoices(void) { return this->Send(SCI_AUTOCACTIVE) != 0; }
	void SetChoiceKeys(const char *sKeys) { this->Send(SCI_AUTOCSETFILLUPS, 0, sKeys); }	//These choose too, and are typed after it: "(.;".
	int Choice(void);						//The selected one, -1 if there is none. During Chosen: that one.
	char ChoiceKey(void) { return this->cChoiceKey; }		//During Chosen: the one of SetChoiceKeys(), or 0.

	//One of Languages.cpp, with its keywords: "cpp", "csharp", "java", "javascript", "json", "sql", "markdown", "yaml", "html", "xml", "css", "scss", "less",
	//	"python", "lua", "rust", "bash", "batch", "asm", "gas", "makefile", "diff", "ini", "toml", "powershell", "cmake", "docker", "registry", "resource",
	//	"linker", "go", "kotlin", "swift", "php", "perl", "ruby", "vb", "pascal", "fsharp", "dart", "zig", "r", "tcl", "latex", "shader", "protobuf",
	//	"fortran", "ada", "cobol", "d", "haskell", "erlang", "vhdl", "verilog", "matlab", "nsis", "lisp", "nim" and "julia". Or the name of any lexer of Lexilla, which has no keywords until SetKeywords().
	//	NULL for none. False if there is no such language.
	bool SetLanguage(const char *sName);
	static const char *LanguageOfFile(const char *sFileName);	//By its extension, or a name like "Makefile". NULL if it is not known.
	void SetKeywords(int iList, const char *sWords);			//With spaces between them. What each list is for differs between the languages.

	//One of System\Fonts. NULL, as at first, is the font of the user if that one has a fixed width, or else the one of the BIOS.
	void SetFont(const Font *pFont);
	//Another color for a style: SCE_* of the language or STYLE_*. A COLOR_* follows the theme. Until the next SetLanguage().
	void SetStyleColors(int iStyle, uint uFore, uint uBack = COLOR_CONTENT);
	void SetStyleBold(int iStyle, bool bBold);

	//A text over the line with iPosition, and starting there, while the user still types. It can be there together with the list of ShowChoices(), and the
	//	list is not over it. It is as large as it needs to be, and wraps. It moves with the text. Esc closes it, and it is gone when the editor has
	//	no focus. The texts are copied.
	void ShowHint(const EDITORHINT *pHint, long iPosition);
	void HideHint(void);
	bool HasHint(void);
	Rect HintArea(void);		//Where it is, in the form. Empty without one, or when the cursor can not be seen.
	EventHandler HintClicked;

	EventHandler Typed;			//A character, after Changed. During both, TypedCharacter() has it. It is 0 when the text was changed in another way.
	char TypedCharacter(void) { return this->cTyped; }
	EventHandler Chosen;		//Choice() of ShowChoices().
	EventHandler MarkClicked;	//A click at the left of a line, where the marks are.
	EventHandler CursorMoved;	//Or the selection, or whether it overwrites.
	EventHandler Changed;		//The text, or whether it is modified.
	//Everything that Scintilla tells, SCN_*. It is in the middle of something: the text can not be changed here.
	EventHandler Notified;
	const SCNotification *Notification(void) { return this->pNotification; }	//During Notified.

protected:
	//The start of the line that Enter makes at iPosition. sText has *pLength characters, at first the indentation of the line before.
	virtual void IndentLine(long iPosition, char *sText, int *pLength, int iSize) { }
	virtual ContextMenu *ClickMenu(void);
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse);
	virtual uint PointerAt(int iX, int iY);
	virtual void OnMouseMove(const MOUSEEVENT *pMouse);
	virtual void OnMouseUp(const MOUSEEVENT *pMouse);
	virtual void OnMouseLeave(void);
	virtual bool OnMouseWheel(const MOUSEEVENT *pMouse);
	virtual bool OnKeyDown(const KEYPRESS *pKey);
	virtual void OnResize(void);
	virtual void OnFontChanged(void);
	virtual void OnGotFocus(void);
	virtual void OnLostFocus(void);

private:
	friend class ControlHost;

	struct SQUIGGLETEXT {
		char *sText;
		char *sNote;
	};

	void Layout(void);
	void ApplyStyles(void);			//The font and the colors of all styles.
	void UpdateNumberWidth(void);
	void UpdateCursorLine(void);
	bool NewLine(void);
	uint ThemeSum(void);
	Rect TextArea(void);			//Without the border and the scroll bars.
	void OnVerticalScroll(Component *pSender);
	void OnHorizontalScroll(Component *pSender);
	void Settled(void);
	void PlaceHint(void);
	int SquiggleAt(long iPosition, SQUIGGLE *peKind = NULL);	//Its index in pSquiggles, or -1.
	void OnMouseRests(Component *pSender);
	void ShowSquiggleText(long iPosition);
	bool PlaceTipText(const EDITORHINT *pTip, long iPosition, long iStart);
	Rect TipLine(long iPosition, long iStart);	//The part of its line that a tip is placed at, in the form.
	void OnTipTimer(Component *pSender);
	bool IsOnTip(void);				//The mouse is on what the tip is about.

	EditorEngine *pEngine;			//NULL without memory: then it stays empty.
	ControlHost *pHost;
	ScrollBar VBar;
	ScrollBar HBar;
	EditMenu *pEditMenu;			//Made when it is needed.
	const Font *pFont;				//What SetFont() got.
	const SCNotification *pNotification;
	uint uStyleFore[SCINTILLA_STYLES];
	uint uStyleBack[SCINTILLA_STYLES];
	bool bStyleBold[SCINTILLA_STYLES];
	uint uThemeSum;					//Of the colors that Scintilla has now.
	bool bLineNumbers;
	int iNumberDigits;
	bool bFolding;
	bool bWantCursorLine;			//What SetCursorLine() got.
	bool bCursorLine;				//The line with the cursor has a color of its own now.
	bool bTextChanged;				//For the events, see Settled().
	bool bMarkClicked;
	int iClickedLine;
	char cTyping;					//For Settled().
	char cTyped;
	char cChoiceKey;
	int iChosen;					//During Chosen, -1 otherwise.
	bool bAsking;					//Nothing changes, so there are no events.
	long iLastCursor;
	long iLastAnchor;
	bool bLastOverwrite;
	SQUIGGLETEXT *pSquiggles;
	int iSquiggles;
	int iSquiggleRoom;				//How many fit in pSquiggles.
	Timer Rest;						//Until the mouse has been still for long enough.
	int iMouseX;					//In the text.
	int iMouseY;
	bool bLink;
	int iShownSquiggle;				//The one whose text is displayed, or -1.
	long iRestPosition;
	long iTipStart;					//Of ShowTip().
	long iTipLength;				//0 without one.
	Control *pTipControl;			//Displayed now, or NULL.
	Rect rTipLine;					//What it is placed at.
	bool bTipOver;					//And not under it.
	Timer TipTimer;
	int iTipAway;					//How often this timer has found the mouse somewhere else.

protected:
	//Room for new virtual functions, see Documentation\Kernel\Compatibility.md.
	virtual void ReservedScintillaEditor1(void);
	virtual void ReservedScintillaEditor2(void);
	virtual void ReservedScintillaEditor3(void);
	virtual void ReservedScintillaEditor4(void);

private:
	void *pReserved[8];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
