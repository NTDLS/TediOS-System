////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SCINTILLA_SCINTILLAEDITOR_CPP_
#define _SCINTILLA_SCINTILLAEDITOR_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <new>

#include "../STDLib.H"
#include "../sprintf.H"
#include "ScintillaEditor.h"
#include "Bridge.h"
#include "Languages.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define BORDER			1
#define TAB_SIZE		4
#define TEXT_MARGIN		4		//Pixels between the left edge or the line numbers and the text.
#define MIN_DIGITS		3		//Room for the line numbers.
#define MARK_MARGIN		0		//The margins of Scintilla, from the left.
#define NUMBER_MARGIN	1
#define FOLD_MARGIN		2
#define FOLDS_WIDTH		14
#define MARKS_WIDTH		18
#define MARK_LINE		LINEMARK_COUNT	//The first of the marks that color a line, one for each of gLineMarks.
#define MAX_INDENT		256		//Of a new line, in bytes.
#define CURSOR_WIDTH	2
#define LIST_TEXT_LEFT		6		//Where a ListBox starts its texts, with the border.
#define LIST_PICTURE_WIDTH	(ICON_SIZE + 4)
#define HINT_MARGIN		5				//Around the text of ShowHint().
#define HINT_GAP		2				//To the line.
#define HINT_WIDTH		640				//It wraps after that, or at the width of the form.
#define HINT_NOTE_LINES	4
#define TIP_NOTE_LINES	12				//The same for ShowTip().
#define REST_TIME		400				//Milliseconds that the mouse is still before it displays the text of a squiggle, or raises MouseRested.
#define TIP_TIME		100				//Milliseconds between two looks at where the mouse is, while a control is the tip.
#define TIP_AWAY		4				//So often it can be somewhere else, on its way from the text to the tip.
#define TIP_MIN_WIDTH	360				//At the right edge of the form, a control moves to the left to have that.
#define TIP_ROOM		220				//With less under the line, a control goes over it if there is more.
#define LINK_INDICATOR	29
#define FIRST_SQUIGGLE	30				//The indicator of SQUIGGLE_WARNING.
#define CHOICE_ROWS		10
#define CHOICE_SEPARATOR	'\n'	//Between the texts of ShowChoices(), and what no text has.
#define CHOICE_TYPE		'\1'

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The marks, in the order of LINEMARK_*. The later ones are drawn over the others.

static const struct {
	int iSymbol;
	uint uColor;
} gMarks[LINEMARK_COUNT] = {
	{ SC_MARK_BOOKMARK, COLOR_MARK_BOOKMARK },
	{ SC_MARK_LEFTRECT, COLOR_MARK_WARNING },
	{ SC_MARK_LEFTRECT, COLOR_MARK_ERROR },
	{ SC_MARK_CIRCLE, COLOR_MARK_BREAKPOINT },
	{ SC_MARK_ARROW, COLOR_MARK_CALLER },
	{ SC_MARK_ARROW, COLOR_MARK_CURRENT }
};

//Those of SetFolding().
static const struct {
	int iMark;
	int iSymbol;
} gFolds[] = {
	{ SC_MARKNUM_FOLDER, SC_MARK_BOXPLUS },
	{ SC_MARKNUM_FOLDEROPEN, SC_MARK_BOXMINUS },
	{ SC_MARKNUM_FOLDERSUB, SC_MARK_VLINE },
	{ SC_MARKNUM_FOLDERTAIL, SC_MARK_LCORNER },
	{ SC_MARKNUM_FOLDEREND, SC_MARK_BOXPLUSCONNECTED },
	{ SC_MARKNUM_FOLDEROPENMID, SC_MARK_BOXMINUSCONNECTED },
	{ SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_TCORNER }
};

//Those that also give the line a color.
static const struct {
	uint uMark;
	uint uColor;
} gLineMarks[] = {
	{ LINEMARK_CALLER, COLOR_CALLER_LINE },
	{ LINEMARK_CURRENT, COLOR_STOPPED_LINE }
};
#define LINE_MARKS		(int)(sizeof(gLineMarks) / sizeof(gLineMarks[0]))

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The call tip and the list are on top of all other controls of the form, and never get the focus:

class TipPane : public Control, public PaneHost {
public:
	TipPane(EditorEngine *pEngine) { this->pEngine = pEngine; }

	virtual Rect Area(void) { return Rect(this->FormX(), this->FormY(), this->Width(), this->Height()); }
	virtual void SetArea(const Rect &rArea);
	virtual void Display(bool bShow);
	virtual void Refresh(const Rect *pArea);

	Control *pEditor;

protected:
	virtual void OnPaint(Painter *pPainter) { this->pEngine->PaintTip(pPainter); }
	virtual void OnMouseDown(const MOUSEEVENT *pMouse) { this->pEngine->ClickTip(pMouse->iX, pMouse->iY); }

private:
	EditorEngine *pEngine;
};

class ListPane : public ListBox, public ListHost {
public:
	ListPane(EditorEngine *pEngine);

	virtual Rect Area(void) { return Rect(this->FormX(), this->FormY(), this->Width(), this->Height()); }
	virtual void SetArea(const Rect &rArea);
	virtual void Display(bool bShow);
	virtual void Refresh(const Rect *pArea) { this->Invalidate(); }
	virtual void ClearItems(void);
	virtual void AddItem(const char *sText);
	virtual int ItemCount(void) { return this->Count(); }
	virtual const char *Item(int iIndex) { return this->ItemText(iIndex); }
	virtual void SelectItem(int iIndex);
	virtual int SelectedItem(void) { return this->SelectedIndex(); }
	virtual int ItemHeight(void) { return this->RowHeight(); }
	virtual int TextLeft(void) { return LIST_TEXT_LEFT + (this->bPictures ? LIST_PICTURE_WIDTH : 0); }
	virtual int WidthOfItem(int iIndex) { return this->ItemWidth(iIndex); }

	Control *pEditor;
	const EDITORCHOICE *pChoices;	//During ShowChoices().
	bool bChoices;					//The items are from there, not from SCI_AUTOCSHOW.
	bool bPictures;

private:
	void OnSelected(Component *pSender) { this->pEngine->ListChanged(false); }
	void OnActivated(Component *pSender) { this->pEngine->ListChanged(true); }

	EditorEngine *pEngine;
};

//The text of ShowHint(). Scintilla does not know it: its own call tip and its list close each other.
class HintPane : public Control {
public:
	HintPane(ScintillaEditor *pEditor);
	~HintPane(void);

	bool Set(const EDITORHINT *pHint, long iPosition);	//False without memory.
	void Measure(int iMaxWidth, int *pWidth, int *pHeight);

	long iPosition;
	bool bOpen;		//Also when the line can not be seen now, and nothing is displayed.
	bool bClicks;	//It raises HintClicked.
	int iNoteLines;	//The most that it displays.

protected:
	virtual void OnPaint(Painter *pPainter);
	virtual void OnMouseDown(const MOUSEEVENT *pMouse)
	{
		if(this->bClicks)
		{
			this->pEditor->HintClicked.Raise(this->pEditor);
		}
	}

private:
	void DrawLines(Painter *pPainter, int iMaxWidth, int *pWidth, int *pHeight);

	ScintillaEditor *pEditor;
	char *sText;
	char *sNote;
	int iMarked;
	int iMarkedEnd;
	int iMaxWidth;		//Of the last Measure().
};

//The editor, for the engine.
class ControlHost : public EditorHost {
public:
	ControlHost(ScintillaEditor *pEditor);
	~ControlHost(void);

	virtual Rect Area(void);
	virtual void SetArea(const Rect &rArea) { }
	virtual void Display(bool bShow) { }
	virtual void Refresh(const Rect *pArea);
	virtual Rect FormArea(void);
	virtual PaneHost *Tip(void);
	virtual ListHost *List(void);
	virtual void TakeFocus(void) { this->pEditor->Focus(); }
	virtual bool SetBars(int iLines, int iLinePage, int iWidth, int iWidthPage);
	virtual void MoveBars(int iTopLine, int iLeft);
	virtual void Notify(const void *pNotification);
	virtual void Settled(void) { this->pEditor->Settled(); }

	ListPane *Choices(void) { return this->pList; }	//NULL if there was none yet.
	HintPane *Hint(bool bMake);						//The same, or without memory.
	HintPane *MouseTip(bool bMake);					//For ShowTip(), and the text of a squiggle.

private:
	ScintillaEditor *pEditor;
	TipPane *pTip;
	ListPane *pList;
	HintPane *pHint;
	HintPane *pMouseTip;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Puts the pane on the form of the editor, or takes it off.
static void DisplayPane(Control *pPane, Control *pEditor, bool bShow)
{
	Form *pForm = pEditor->FindForm();
	if(!bShow)
	{
		if(pPane->Parent())
		{
			pPane->Parent()->Remove(pPane);
		}
	}
	else if(pForm && !pPane->Parent())
	{
		pForm->Add(pPane);
	}
}

//The children of a form are positioned in its client area. What does not fit at the right moves to the left.
static void PlacePane(Control *pPane, Control *pEditor, const Rect &rArea)
{
	Form *pForm = pEditor->FindForm();
	if(pForm)
	{
		const Rect rClient = pForm->ClientRect();
		int iLeft = rArea.iX - rClient.iX;
		iLeft = (iLeft + rArea.iWidth > rClient.iWidth) ? rClient.iWidth - rArea.iWidth : iLeft;
		pPane->SetBounds((iLeft > 0) ? iLeft : 0, rArea.iY - rClient.iY, rArea.iWidth, rArea.iHeight);
	}
}

void TipPane::SetArea(const Rect &rArea)
{
	PlacePane(this, this->pEditor, rArea);
}

void TipPane::Display(bool bShow)
{
	DisplayPane(this, this->pEditor, bShow);
}

void TipPane::Refresh(const Rect *pArea)
{
	this->Invalidate();
}

ListPane::ListPane(EditorEngine *pEngine)
{
	this->pEngine = pEngine;
	this->pChoices = NULL;
	this->bChoices = false;
	this->bPictures = false;
	this->SetTabStop(false);
	this->SelectedIndexChanged.Add(this, &ListPane::OnSelected);
	this->ItemActivated.Add(this, &ListPane::OnActivated);
}

void ListPane::SetArea(const Rect &rArea)
{
	PlacePane(this, this->pEditor, rArea);
}

void ListPane::Display(bool bShow)
{
	DisplayPane(this, this->pEditor, bShow);
}

void ListPane::ClearItems(void)
{
	this->bChoices = this->pChoices != NULL;
	this->bPictures = false;
	this->Clear();
}

void ListPane::AddItem(const char *sText)
{
	const int iItem = ListBox::Add(sText);
	if(this->pChoices && iItem >= 0)
	{
		this->SetItemDetail(iItem, this->pChoices[iItem].sDetail);
		this->SetItemImage(iItem, this->pChoices[iItem].pImage);
		this->bPictures = this->bPictures || this->pChoices[iItem].pImage;
	}
}

void ListPane::SelectItem(int iIndex)
{
	this->SetSelectedIndex(iIndex);
	this->EnsureVisible(iIndex);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

HintPane::HintPane(ScintillaEditor *pEditor)
{
	this->pEditor = pEditor;
	this->sText = NULL;
	this->sNote = NULL;
	this->iMarked = 0;
	this->iMarkedEnd = 0;
	this->iMaxWidth = 0;
	this->iPosition = 0;
	this->bOpen = false;
	this->bClicks = true;
	this->iNoteLines = HINT_NOTE_LINES;
}

HintPane::~HintPane(void)
{
	free(this->sText);
	free(this->sNote);
}

//NULL without memory.
static char *CopyOf(const char *sText)
{
	char *sCopy = (char *)malloc(strlen(sText) + 1);
	return sCopy ? strcpy(sCopy, sText) : NULL;
}

bool HintPane::Set(const EDITORHINT *pHint, long iPosition)
{
	char *sNewText = CopyOf(pHint->sText);
	char *sNewNote = CopyOf(pHint->sNote ? pHint->sNote : "");
	if(!sNewText || !sNewNote)
	{
		free(sNewText);
		free(sNewNote);
		return false;
	}
	free(this->sText);
	free(this->sNote);
	this->sText = sNewText;
	this->sNote = sNewNote;
	this->iMarked = pHint->iMarked;
	this->iMarkedEnd = pHint->iMarked + pHint->iMarkedLength;
	this->iPosition = iPosition;
	this->Invalidate();
	return true;
}

//How many characters fit in a line, up to the last space if not all do. At least one.
static int FitsInLine(const char *sText, int iMaxWidth)
{
	int iWidth = 0;
	int iSpace = 0;
	int iLength = 0;
	for(; sText[iLength] && sText[iLength] != '\n'; iLength++)
	{
		iWidth += Painter::CharWidth(sText[iLength]);
		if(iWidth > iMaxWidth && iLength > 0)
		{
			return iSpace ? iSpace : iLength;
		}
		iSpace = (sText[iLength] == ' ') ? iLength + 1 : iSpace;
	}
	return iLength;
}

static int WidthOf(const char *sText, int iLength)
{
	int iWidth = 0;
	for(int iChar = 0; iChar < iLength; iChar++)
	{
		iWidth += Painter::CharWidth(sText[iChar]);
	}
	return iWidth;
}

//Only measures without a painter.
void HintPane::DrawLines(Painter *pPainter, int iMaxWidth, int *pWidth, int *pHeight)
{
	const int iRow = Painter::LineHeight();
	int iY = HINT_MARGIN;
	int iWidest = 0;
	for(int iPart = 0; iPart < 2; iPart++)
	{
		const char *sLines = iPart ? this->sNote : this->sText;
		const char *sLine = sLines;
		for(int iLine = 0; sLine && *sLine && (!iPart || iLine < this->iNoteLines); iLine++)
		{
			const int iLength = FitsInLine(sLine, iMaxWidth);
			//Before what is marked, that, and after it.
			const int iFirst = (int)(sLine - sLines);
			int iEnds[3];
			iEnds[0] = iPart ? iLength : this->iMarked - iFirst;
			iEnds[1] = iPart ? iLength : this->iMarkedEnd - iFirst;
			iEnds[2] = iLength;
			int iFrom = 0;
			int iX = HINT_MARGIN;
			for(int iEnd = 0; iEnd < 3; iEnd++)
			{
				const int iUntil = (iEnds[iEnd] < iFrom) ? iFrom : (iEnds[iEnd] > iLength) ? iLength : iEnds[iEnd];
				const int iWidth = WidthOf(sLine + iFrom, iUntil - iFrom);
				if(pPainter && iUntil > iFrom)
				{
					if(iEnd == 1)
					{
						pPainter->FillRect(iX, iY, iWidth, iRow, COLOR_SELECT_DIM);
					}
					pPainter->DrawText(iX, iY, sLine + iFrom, iPart ? COLOR_GRAY_TEXT : (iEnd == 1) ? COLOR_SYNTAX_KEYWORD : COLOR_TEXT, iUntil - iFrom);
				}
				iX += iWidth;
				iFrom = iUntil;
			}
			iWidest = (iX > iWidest) ? iX : iWidest;
			iY += iRow;
			sLine += iLength + (sLine[iLength] == '\n' ? 1 : 0);
		}
	}
	*pWidth = iWidest + HINT_MARGIN;
	*pHeight = iY + HINT_MARGIN;
}

void HintPane::Measure(int iMaxWidth, int *pWidth, int *pHeight)
{
	this->iMaxWidth = iMaxWidth - 2 * HINT_MARGIN;
	this->DrawLines(NULL, this->iMaxWidth, pWidth, pHeight);
}

void HintPane::OnPaint(Painter *pPainter)
{
	int iTextWidth;
	int iTextHeight;
	pPainter->FillRect(0, 0, this->iWidth, this->iHeight, COLOR_FACE);
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, COLOR_BORDER);
	this->DrawLines(pPainter, this->iMaxWidth, &iTextWidth, &iTextHeight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ControlHost::ControlHost(ScintillaEditor *pEditor)
{
	this->pEditor = pEditor;
	this->pTip = NULL;
	this->pList = NULL;
	this->pHint = NULL;
	this->pMouseTip = NULL;
}

ControlHost::~ControlHost(void)
{
	delete this->pTip;
	delete this->pList;
	delete this->pHint;
	delete this->pMouseTip;
}

Rect ControlHost::Area(void)
{
	return this->pEditor->TextArea().Offset(this->pEditor->FormX(), this->pEditor->FormY());
}

void ControlHost::Refresh(const Rect *pArea)
{
	const Rect rText = this->pEditor->TextArea();
	this->pEditor->Invalidate(pArea ? pArea->Offset(rText.iX, rText.iY) : rText);
}

Rect ControlHost::FormArea(void)
{
	Form *pForm = this->pEditor->FindForm();
	return pForm ? pForm->ClientRect() : Rect();
}

PaneHost *ControlHost::Tip(void)
{
	if(!this->pTip)
	{
		this->pTip = new(std::nothrow) TipPane(this->pEditor->pEngine);
		if(this->pTip)
		{
			this->pTip->pEditor = this->pEditor;
		}
	}
	return this->pTip;
}

ListHost *ControlHost::List(void)
{
	if(!this->pList)
	{
		this->pList = new(std::nothrow) ListPane(this->pEditor->pEngine);
		if(this->pList)
		{
			this->pList->pEditor = this->pEditor;
		}
	}
	return this->pList;
}

HintPane *ControlHost::Hint(bool bMake)
{
	if(!this->pHint && bMake)
	{
		this->pHint = new(std::nothrow) HintPane(this->pEditor);
	}
	return this->pHint;
}

HintPane *ControlHost::MouseTip(bool bMake)
{
	if(!this->pMouseTip && bMake)
	{
		this->pMouseTip = new(std::nothrow) HintPane(this->pEditor);
		if(this->pMouseTip)
		{
			this->pMouseTip->bClicks = false;
			this->pMouseTip->SetMouseThrough(true);
			this->pMouseTip->iNoteLines = TIP_NOTE_LINES;
		}
	}
	return this->pMouseTip;
}

//Scintilla lays the text out again when something changed, so only say so when it did.
bool ControlHost::SetBars(int iLines, int iLinePage, int iWidth, int iWidthPage)
{
	ScrollBar *pVertical = &this->pEditor->VBar;
	ScrollBar *pHorizontal = &this->pEditor->HBar;
	const bool bChanged = pVertical->Maximum() != iLines || pVertical->Page() != iLinePage || pHorizontal->Maximum() != iWidth || pHorizontal->Page() != iWidthPage;
	pVertical->SetRange(iLines, iLinePage);
	pHorizontal->SetRange(iWidth, iWidthPage);
	return bChanged;
}

void ControlHost::MoveBars(int iTopLine, int iLeft)
{
	this->pEditor->VBar.SetValue(iTopLine);
	this->pEditor->HBar.SetValue(iLeft);
}

void ControlHost::Notify(const void *pNotification)
{
	const SCNotification *pWhat = (const SCNotification *)pNotification;
	switch(pWhat->nmhdr.code)
	{
		case SCN_MODIFIED:
			if(pWhat->modificationType & (SC_MOD_INSERTTEXT | SC_MOD_DELETETEXT))
			{
				this->pEditor->bTextChanged = true;
			}
			break;
		case SCN_SAVEPOINTREACHED:
		case SCN_SAVEPOINTLEFT:
			this->pEditor->bTextChanged = true;
			break;
		case SCN_MARGINCLICK:
			if(pWhat->margin == MARK_MARGIN)
			{
				this->pEditor->iClickedLine = (int)this->pEditor->Send(SCI_LINEFROMPOSITION, pWhat->position);
				this->pEditor->bMarkClicked = true;
			}
			break;
		case SCN_CHARADDED:
			this->pEditor->cTyping = (char)pWhat->ch;
			break;
		case SCN_AUTOCSELECTION:
			if(this->pList && this->pList->bChoices)
			{
				//Without the list, Scintilla does not put the text of the item in itself.
				this->pEditor->iChosen = this->pList->SelectedIndex();
				this->pEditor->Send(SCI_AUTOCCANCEL);
				this->pEditor->cChoiceKey = (pWhat->listCompletionMethod == SC_AC_FILLUP) ? (char)pWhat->ch : '\0';
				this->pEditor->Chosen.Raise(this->pEditor);
				this->pEditor->iChosen = -1;
			}
			break;
		case SCN_ZOOM:
			this->pEditor->iNumberDigits = 0; //The numbers have another size.
			break;
	}
	if(!this->pEditor->Notified.IsEmpty())
	{
		const SCNotification *pBefore = this->pEditor->pNotification;
		this->pEditor->pNotification = pWhat;
		this->pEditor->Notified.Raise(this->pEditor);
		this->pEditor->pNotification = pBefore;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ScintillaEditor::ScintillaEditor(void)
	: VBar(true), HBar(false)
{
	this->pEngine = NULL;
	this->pEditMenu = NULL;
	this->pFont = NULL;
	this->pNotification = NULL;
	this->uThemeSum = 0;
	this->bLineNumbers = false;
	this->iNumberDigits = 0;
	this->bFolding = false;
	this->bWantCursorLine = true;
	this->bCursorLine = true;
	this->bTextChanged = false;
	this->bMarkClicked = false;
	this->iClickedLine = 0;
	this->cTyping = '\0';
	this->cTyped = '\0';
	this->cChoiceKey = '\0';
	this->iChosen = -1;
	this->bAsking = false;
	this->iLastCursor = 0;
	this->iLastAnchor = 0;
	this->bLastOverwrite = false;
	this->pSquiggles = NULL;
	this->iSquiggles = 0;
	this->iSquiggleRoom = 0;
	this->iMouseX = -1;
	this->iMouseY = -1;
	this->bLink = false;
	this->iShownSquiggle = -1;
	this->iRestPosition = -1;
	this->iTipStart = 0;
	this->iTipLength = 0;
	this->pTipControl = NULL;
	this->bTipOver = false;
	this->iTipAway = 0;
	this->TipTimer.SetInterval(TIP_TIME);
	this->TipTimer.Tick.Add(this, &ScintillaEditor::OnTipTimer);
	this->Rest.SetInterval(REST_TIME);
	this->Rest.Tick.Add(this, &ScintillaEditor::OnMouseRests);
	this->iWidth = 200;
	this->iHeight = 100;
	this->SetTabStop(true);
	this->VBar.Scroll.Add(this, &ScintillaEditor::OnVerticalScroll);
	this->HBar.Scroll.Add(this, &ScintillaEditor::OnHorizontalScroll);
	Control::Add(&this->VBar);
	Control::Add(&this->HBar);
	//The C++ library in here throws when it has no memory, unlike the one of TightOS.
	this->pHost = new(std::nothrow) ControlHost(this);
	this->pEngine = this->pHost ? EditorEngine::Create(this->pHost) : NULL;

	this->Send(SCI_SETTABWIDTH, TAB_SIZE);
	this->Send(SCI_SETSCROLLWIDTH, 1);
	this->Send(SCI_SETSCROLLWIDTHTRACKING, true);
	this->Send(SCI_SETCARETWIDTH, CURSOR_WIDTH);
	this->Send(SCI_SETCARETLINEVISIBLEALWAYS, false);
	this->Send(SCI_USEPOPUP, SC_POPUP_NEVER);			//ClickMenu() has it.
	this->Send(SCI_SETMARGINTYPEN, MARK_MARGIN, SC_MARGIN_SYMBOL);
	this->Send(SCI_SETMARGINMASKN, MARK_MARGIN, (1 << LINEMARK_COUNT) - 1);
	this->Send(SCI_SETMARGINSENSITIVEN, MARK_MARGIN, true);
	this->Send(SCI_SETMARGINWIDTHN, MARK_MARGIN, 0);
	this->Send(SCI_SETMARGINTYPEN, NUMBER_MARGIN, SC_MARGIN_NUMBER);
	this->Send(SCI_SETMARGINMASKN, NUMBER_MARGIN, 0);
	this->Send(SCI_SETMARGINWIDTHN, NUMBER_MARGIN, 0);
	this->Send(SCI_SETMARGINTYPEN, FOLD_MARGIN, SC_MARGIN_SYMBOL);
	this->Send(SCI_SETMARGINMASKN, FOLD_MARGIN, (long)(uint)SC_MASK_FOLDERS);
	this->Send(SCI_SETMARGINSENSITIVEN, FOLD_MARGIN, true);
	this->Send(SCI_SETMARGINWIDTHN, FOLD_MARGIN, 0);
	this->Send(SCI_SETAUTOMATICFOLD, SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE);
	for(uint uFold = 0; uFold < sizeof(gFolds) / sizeof(gFolds[0]); uFold++)
	{
		this->Send(SCI_MARKERDEFINE, gFolds[uFold].iMark, gFolds[uFold].iSymbol);
	}
	for(int iMark = 0; iMark < LINEMARK_COUNT; iMark++)
	{
		this->Send(SCI_MARKERDEFINE, iMark, gMarks[iMark].iSymbol);
	}
	for(int iMark = 0; iMark < LINE_MARKS; iMark++)
	{
		this->Send(SCI_MARKERDEFINE, MARK_LINE + iMark, SC_MARK_BACKGROUND);
	}
	this->Send(SCI_INDICSETSTYLE, LINK_INDICATOR, INDIC_PLAIN);
	for(int iKind = 0; iKind < SQUIGGLE_COUNT; iKind++)
	{
		this->Send(SCI_INDICSETSTYLE, FIRST_SQUIGGLE + iKind, INDIC_SQUIGGLE);
	}
	this->Send(SCI_SETMARGINLEFT, 0, TEXT_MARGIN);
	this->SetLanguage(NULL);
	this->Layout();
}

ScintillaEditor::~ScintillaEditor(void)
{
	this->HideTip();
	this->ClearSquiggles();
	free(this->pSquiggles);
	delete this->pEngine;
	this->pEngine = NULL;
	delete this->pHost;
	delete this->pEditMenu;
}

long ScintillaEditor::Send(uint uMessage, size_t uFirst, long iSecond)
{
	return this->pEngine ? this->pEngine->Send(uMessage, uFirst, iSecond) : 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The text:

bool ScintillaEditor::LoadText(const char *pText, long iLength)
{
	const bool bReadOnly = this->ReadOnly();
	long iBreak = 0;
	while(iBreak < iLength && pText[iBreak] != '\n' && pText[iBreak] != '\r')
	{
		iBreak++;
	}
	const bool bCRLF = iBreak + 1 < iLength && pText[iBreak] == '\r' && pText[iBreak + 1] == '\n';

	this->Send(SCI_SETREADONLY, false);
	this->Send(SCI_CANCEL);
	this->HideTip();
	this->ClearSquiggles();
	this->Send(SCI_SETUNDOCOLLECTION, false);
	this->Send(SCI_CLEARALL);
	this->Send(SCI_MARKERDELETEALL, (size_t)-1); //Those of all lines are at the first one now.
	this->Send(SCI_SETEOLMODE, bCRLF ? SC_EOL_CRLF : SC_EOL_LF);
	this->Send(SCI_SETSCROLLWIDTH, 1);
	this->Send(SCI_SETSTATUS, SC_STATUS_OK);
	this->Send(SCI_ADDTEXT, iLength, pText);
	const bool bOK = this->pEngine && this->Send(SCI_GETSTATUS) < SC_STATUS_WARN_START && this->Send(SCI_GETSTATUS) == SC_STATUS_OK;
	if(!bOK)
	{
		this->Send(SCI_SETSTATUS, SC_STATUS_OK);
		this->Send(SCI_CLEARALL);
	}
	this->Send(SCI_SETUNDOCOLLECTION, true);
	this->Send(SCI_EMPTYUNDOBUFFER);
	this->Send(SCI_SETSAVEPOINT);
	this->Send(SCI_GOTOPOS, 0);
	this->Send(SCI_SETREADONLY, bReadOnly);
	return bOK;
}

bool ScintillaEditor::LoadFile(const char *sPath, uint uMaxSize, char *sWhy)
{
	uint uLength;
	char *pText = TextFile::Read(sPath, uMaxSize, &uLength, sWhy);
	const bool bOK = pText && this->LoadText(pText, uLength);
	if(pText && !bOK)
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "There is not enough memory for %s.", sPath);
	}
	free(pText);
	return bOK;
}

bool ScintillaEditor::SaveFile(const char *sPath, char *sWhy)
{
	const char *pText = (const char *)this->Send(SCI_GETCHARACTERPOINTER); //Its own text, not a copy.
	if(!pText)
	{
		snprintf(sWhy, TEXTFILE_WHY_SIZE, "There is not enough memory to save.");
		return false;
	}
	if(!TextFile::Write(sPath, pText, (uint)this->Length(), sWhy))
	{
		return false;
	}
	this->SetSaved();
	return true;
}

void ScintillaEditor::InsertText(const char *sText)
{
	if(this->Send(SCI_GETEOLMODE) != SC_EOL_CRLF)
	{
		this->Send(SCI_REPLACESEL, 0, sText);
		return;
	}
	char *pText = (char *)malloc(2 * strlen(sText) + 1);
	int iUsed = 0;
	for(int iPos = 0; pText && sText[iPos]; iPos++)
	{
		if(sText[iPos] == '\n' && (iPos == 0 || sText[iPos - 1] != '\r'))
		{
			pText[iUsed++] = '\r';
		}
		pText[iUsed++] = sText[iPos];
	}
	if(pText)
	{
		pText[iUsed] = '\0';
		this->Send(SCI_REPLACESEL, 0, pText);
	}
	free(pText);
}

char *ScintillaEditor::Text(long *pLength)
{
	const long iLength = this->Length();
	char *pText = (char *)malloc(iLength + 1);
	if(pText)
	{
		pText[0] = '\0';
		this->Send(SCI_GETTEXT, iLength, (long)pText);
	}
	if(pLength)
	{
		*pLength = pText ? iLength : 0;
	}
	return pText;
}

char *ScintillaEditor::SelectedText(long *pLength)
{
	const long iLength = this->Send(SCI_GETSELTEXT); //Without the zero.
	char *pText = (char *)malloc(iLength + 1);
	if(pText)
	{
		pText[0] = '\0';
		this->Send(SCI_GETSELTEXT, 0, (long)pText);
	}
	if(pLength)
	{
		*pLength = pText ? iLength : 0;
	}
	return pText;
}

void ScintillaEditor::Select(long iStart, long iEnd)
{
	this->Send(SCI_ENSUREVISIBLEENFORCEPOLICY, this->Send(SCI_LINEFROMPOSITION, iEnd));
	this->Send(SCI_SETSEL, iStart, iEnd);
}

void ScintillaEditor::GoToLine(int iLine)
{
	this->Send(SCI_ENSUREVISIBLE, iLine);
	this->Send(SCI_GOTOLINE, iLine);
	this->Send(SCI_VERTICALCENTRECARET);
}

bool ScintillaEditor::IsLineVisible(int iLine)
{
	const long iRow = this->Send(SCI_VISIBLEFROMDOCLINE, iLine) - this->Send(SCI_GETFIRSTVISIBLELINE);
	return this->Send(SCI_GETLINEVISIBLE, iLine) && iRow >= 0 && iRow < this->Send(SCI_LINESONSCREEN);
}

//Enter: the new line has the indentation of the one before. False if Scintilla has to do it, like with more than one cursor.
bool ScintillaEditor::NewLine(void)
{
	if(this->ReadOnly() || this->Send(SCI_AUTOCACTIVE) || this->Send(SCI_GETSELECTIONS) > 1)
	{
		return false;
	}
	char sText[1 + MAX_INDENT + 1] = "\n";
	const long iPosition = this->Send(SCI_GETSELECTIONSTART);
	const long iStart = this->Send(SCI_POSITIONFROMLINE, this->Send(SCI_LINEFROMPOSITION, iPosition));
	int iLength = 0;
	while(iStart + iLength < iPosition && iLength < MAX_INDENT)
	{
		const char cChar = (char)this->Send(SCI_GETCHARAT, iStart + iLength);
		if(cChar != ' ' && cChar != '\t')
		{
			break;
		}
		sText[1 + iLength++] = cChar;
	}
	this->IndentLine(iPosition, sText + 1, &iLength, MAX_INDENT);
	sText[1 + iLength] = '\0';
	this->InsertText(sText);
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Marks:

void ScintillaEditor::SetMarks(bool bShow)
{
	this->Send(SCI_SETMARGINWIDTHN, MARK_MARGIN, bShow ? MARKS_WIDTH : 0);
}

uint ScintillaEditor::Mark(int iLine)
{
	return (uint)this->Send(SCI_MARKERGET, iLine) & ((1 << LINEMARK_COUNT) - 1);
}

void ScintillaEditor::SetMark(int iLine, uint uMarks)
{
	for(int iMark = 0; iMark < LINE_MARKS; iMark++)
	{
		uMarks |= (uMarks & gLineMarks[iMark].uMark) ? 1 << (MARK_LINE + iMark) : 0;
	}
	for(int iMark = 0; iMark < MARK_LINE + LINE_MARKS; iMark++)
	{
		const uint uBit = 1 << iMark;
		while(!(uMarks & uBit) && (this->Send(SCI_MARKERGET, iLine) & uBit))
		{
			this->Send(SCI_MARKERDELETE, iLine, iMark); //It has two of them after a line with one was joined to another one.
		}
		if((uMarks & uBit) && !(this->Send(SCI_MARKERGET, iLine) & uBit))
		{
			this->Send(SCI_MARKERADD, iLine, iMark);
		}
	}
	this->UpdateCursorLine();
}

void ScintillaEditor::ClearMarks(uint uMarks)
{
	for(int iMark = 0; iMark < LINEMARK_COUNT; iMark++)
	{
		if(uMarks & (1 << iMark))
		{
			this->Send(SCI_MARKERDELETEALL, iMark);
		}
	}
	for(int iMark = 0; iMark < LINE_MARKS; iMark++)
	{
		if(uMarks & gLineMarks[iMark].uMark)
		{
			this->Send(SCI_MARKERDELETEALL, MARK_LINE + iMark);
		}
	}
	this->UpdateCursorLine();
}

int ScintillaEditor::FindMark(int iLine, uint uMarks, bool bForward)
{
	return (int)this->Send(bForward ? SCI_MARKERNEXT : SCI_MARKERPREVIOUS, iLine, (long)uMarks);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int SearchFlags(uint uFlags)
{
	return ((uFlags & FIND_CASE) ? SCFIND_MATCHCASE : 0) | ((uFlags & FIND_WORD) ? SCFIND_WHOLEWORD : 0);
}

bool ScintillaEditor::Find(const char *sText, bool *pWrapped, uint uFlags)
{
	const bool bUp = (uFlags & FIND_UP) != 0;
	const long iEnd = this->Length();
	const long iFrom = this->Send(bUp ? SCI_GETSELECTIONSTART : SCI_GETSELECTIONEND);
	*pWrapped = false;
	if(!*sText)
	{
		return false;
	}
	this->Send(SCI_SETSEARCHFLAGS, SearchFlags(uFlags));
	this->Send(SCI_SETTARGETRANGE, iFrom, bUp ? 0 : iEnd);
	long iFound = this->Send(SCI_SEARCHINTARGET, strlen(sText), sText);
	if(iFound < 0)
	{
		*pWrapped = true;
		this->Send(SCI_SETTARGETRANGE, bUp ? iEnd : 0, bUp ? 0 : iEnd);
		iFound = this->Send(SCI_SEARCHINTARGET, strlen(sText), sText);
	}
	if(iFound < 0)
	{
		return false;
	}
	this->Select(iFound, this->Send(SCI_GETTARGETEND));
	return true;
}

int ScintillaEditor::ReplaceAll(const char *sFind, const char *sReplace, uint uFlags)
{
	int iCount = 0;
	if(!*sFind || this->ReadOnly())
	{
		return 0;
	}
	this->Send(SCI_SETSEARCHFLAGS, SearchFlags(uFlags));
	this->Send(SCI_BEGINUNDOACTION);
	this->Send(SCI_SETTARGETRANGE, 0, this->Length());
	while(this->Send(SCI_SEARCHINTARGET, strlen(sFind), sFind) >= 0)
	{
		this->Send(SCI_REPLACETARGET, strlen(sReplace), sReplace);
		this->Send(SCI_SETTARGETRANGE, this->Send(SCI_GETTARGETEND), this->Length());
		iCount++;
	}
	this->Send(SCI_ENDUNDOACTION);
	return iCount;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Choices:

void ScintillaEditor::ShowChoices(const EDITORCHOICE *pChoices, int iCount, int iEntered)
{
	ListPane *pList = (iCount > 0 && this->pEngine) ? (ListPane *)this->pHost->List() : NULL;
	int iLength = 1;
	for(int iChoice = 0; iChoice < iCount; iChoice++)
	{
		iLength += strlen(pChoices[iChoice].sText) + 1;
	}
	char *sList = pList ? (char *)malloc(iLength) : NULL;
	if(!sList)
	{
		this->HideChoices();
		return;
	}
	int iUsed = 0;
	for(int iChoice = 0; iChoice < iCount; iChoice++)
	{
		if(iChoice)
		{
			sList[iUsed++] = CHOICE_SEPARATOR;
		}
		strcpy(sList + iUsed, pChoices[iChoice].sText);
		iUsed += strlen(pChoices[iChoice].sText);
	}
	sList[iUsed] = '\0';
	const long iSeparator = this->Send(SCI_AUTOCGETSEPARATOR);
	const long iType = this->Send(SCI_AUTOCGETTYPESEPARATOR);
	this->Send(SCI_AUTOCSETSEPARATOR, CHOICE_SEPARATOR);
	this->Send(SCI_AUTOCSETTYPESEPARATOR, CHOICE_TYPE);
	this->Send(SCI_AUTOCSETORDER, SC_ORDER_CUSTOM);
	this->Send(SCI_AUTOCSETOPTIONS, SC_AUTOCOMPLETE_SELECT_FIRST_ITEM);	//Not another one while the user types: the application has the next list soon.
	this->Send(SCI_AUTOCSETCHOOSESINGLE, false);
	this->Send(SCI_AUTOCSETCANCELATSTART, false);
	this->Send(SCI_AUTOCSETMAXHEIGHT, CHOICE_ROWS);
	this->Send(SCI_AUTOCSTOPS, 0, " \t!\"#$%&'()*+,-./:;<=>?@[\\]^`{|}~");
	pList->pChoices = pChoices;
	this->Send(SCI_AUTOCSHOW, iEntered, sList);
	pList->pChoices = NULL;
	this->PlaceHint(); //The list can be over it.
	this->Send(SCI_AUTOCSETSEPARATOR, iSeparator);
	this->Send(SCI_AUTOCSETTYPESEPARATOR, iType);
	free(sList);
}

int ScintillaEditor::Choice(void)
{
	if(this->iChosen >= 0)
	{
		return this->iChosen;
	}
	return (this->pHost && this->pHost->Choices()) ? this->pHost->Choices()->SelectedIndex() : -1;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The hint:

void ScintillaEditor::ShowHint(const EDITORHINT *pHint, long iPosition)
{
	HintPane *pPane = this->pHost ? this->pHost->Hint(true) : NULL;
	if(pPane)
	{
		pPane->bOpen = pPane->Set(pHint, iPosition);
		this->PlaceHint();
	}
}

void ScintillaEditor::HideHint(void)
{
	HintPane *pPane = this->pHost ? this->pHost->Hint(false) : NULL;
	if(pPane && pPane->bOpen)
	{
		pPane->bOpen = false;
		DisplayPane(pPane, this, false);
	}
}

bool ScintillaEditor::HasHint(void)
{
	return this->pHost && this->pHost->Hint(false) && this->pHost->Hint(false)->bOpen;
}

Rect ScintillaEditor::HintArea(void)
{
	HintPane *pPane = this->HasHint() ? this->pHost->Hint(false) : NULL;
	return (pPane && pPane->Parent()) ? Rect(pPane->FormX(), pPane->FormY(), pPane->Width(), pPane->Height()) : Rect();
}

//Over its line. If there is no room, it is under the one with the cursor. The list keeps its place.
void ScintillaEditor::PlaceHint(void)
{
	Form *pForm = this->FindForm();
	if(!this->HasHint() || !pForm)
	{
		return;
	}
	HintPane *pPane = this->pHost->Hint(false);
	const bool bBefore = this->bAsking;
	this->bAsking = true;
	const long iCursor = this->CursorPosition();
	const int iRow = (int)this->Send(SCI_TEXTHEIGHT, 0);
	const Rect rText = this->pHost->Area();
	long iAt = pPane->iPosition;
	int iLine = (int)this->Send(SCI_POINTYFROMPOSITION, 0, iAt);
	const int iCursorLine = (int)this->Send(SCI_POINTYFROMPOSITION, 0, iCursor);
	if(iLine < 0 || iLine >= rText.iHeight)
	{
		iLine = iCursorLine; //The call started in a line that can not be seen.
		iAt = this->Send(SCI_POSITIONFROMLINE, this->Send(SCI_LINEFROMPOSITION, iCursor));
	}
	const int iLeft = (int)this->Send(SCI_POINTXFROMPOSITION, 0, iAt);
	const bool bList = this->HasChoices() && this->pHost->Choices();
	this->bAsking = bBefore;

	const Rect rClient = pForm->ClientRect();
	int iPaneWidth;
	int iPaneHeight;
	pPane->Measure((rClient.iWidth < HINT_WIDTH) ? rClient.iWidth : HINT_WIDTH, &iPaneWidth, &iPaneHeight);
	Rect rPane(rText.iX + ((iLeft > 0) ? iLeft : 0), rText.iY + iLine - HINT_GAP - iPaneHeight, iPaneWidth, iPaneHeight);
	const Rect rList = bList ? this->pHost->Choices()->Area() : Rect();
	if(!rPane.Intersect(rList).IsEmpty())
	{
		rPane.iY = rList.iY - HINT_GAP - iPaneHeight;
	}
	if(rPane.iY < rClient.iY)
	{
		rPane.iY = rText.iY + iCursorLine + iRow + HINT_GAP;
		rPane.iY = rPane.Intersect(rList).IsEmpty() ? rPane.iY : rList.Bottom() + HINT_GAP;
	}
	const bool bSeen = iLine >= 0 && iLine < rText.iHeight;
	if(bSeen)
	{
		PlacePane(pPane, this, rPane);
	}
	DisplayPane(pPane, this, bSeen);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The squiggles. The value of an indicator says which of the texts is the one of that place, from 1:

void ScintillaEditor::AddSquiggle(SQUIGGLE eKind, long iStart, long iLength, const char *sText, const char *sNote)
{
	if(this->iSquiggles == this->iSquiggleRoom)
	{
		const int iRoom = this->iSquiggleRoom ? 2 * this->iSquiggleRoom : 16;
		SQUIGGLETEXT *pNew = (SQUIGGLETEXT *)realloc(this->pSquiggles, iRoom * sizeof(SQUIGGLETEXT));
		if(!pNew)
		{
			return;
		}
		this->pSquiggles = pNew;
		this->iSquiggleRoom = iRoom;
	}
	SQUIGGLETEXT New;
	New.sText = CopyOf(sText);
	New.sNote = CopyOf(sNote ? sNote : "");
	if(!New.sText || !New.sNote)
	{
		free(New.sText);
		free(New.sNote);
		return;
	}
	this->pSquiggles[this->iSquiggles++] = New;
	this->Send(SCI_SETINDICATORCURRENT, FIRST_SQUIGGLE + eKind);
	this->Send(SCI_SETINDICATORVALUE, this->iSquiggles);
	this->Send(SCI_INDICATORFILLRANGE, iStart, iLength);
}

void ScintillaEditor::ClearSquiggles(void)
{
	if(this->iShownSquiggle >= 0)
	{
		this->HideTip();
	}
	for(int iKind = 0; iKind < SQUIGGLE_COUNT && this->iSquiggles; iKind++)
	{
		this->Send(SCI_SETINDICATORCURRENT, FIRST_SQUIGGLE + iKind);
		this->Send(SCI_INDICATORCLEARRANGE, 0, this->Length());
	}
	while(this->iSquiggles)
	{
		this->iSquiggles--;
		free(this->pSquiggles[this->iSquiggles].sText);
		free(this->pSquiggles[this->iSquiggles].sNote);
	}
}

void ScintillaEditor::SetLink(long iStart, long iLength)
{
	if(this->bLink || iLength > 0)
	{
		this->Send(SCI_SETINDICATORCURRENT, LINK_INDICATOR);
		this->Send(SCI_INDICATORCLEARRANGE, 0, this->Length());
		this->Send(SCI_SETINDICATORVALUE, 1);
		this->Send(SCI_INDICATORFILLRANGE, iStart, iLength);
		this->bLink = iLength > 0;
	}
}

long ScintillaEditor::PositionAt(int iX, int iY)
{
	return this->Send(SCI_CHARPOSITIONFROMPOINTCLOSE, iX - BORDER, iY - BORDER);
}

int ScintillaEditor::SquiggleAt(long iPosition, SQUIGGLE *peKind)
{
	for(int iKind = SQUIGGLE_COUNT - 1; iKind >= 0 && this->iSquiggles && iPosition >= 0; iKind--)
	{
		const int iValue = (int)this->Send(SCI_INDICATORVALUEAT, FIRST_SQUIGGLE + iKind, iPosition);
		if(iValue > 0 && iValue <= this->iSquiggles)
		{
			if(peKind)
			{
				*peKind = (SQUIGGLE)iKind;
			}
			return iValue - 1;
		}
	}
	return -1;
}

const char *ScintillaEditor::SquiggleText(long iPosition)
{
	const int iSquiggle = this->SquiggleAt(iPosition);
	return (iSquiggle >= 0) ? this->pSquiggles[iSquiggle].sText : NULL;
}

Rect ScintillaEditor::TipArea(void)
{
	Control *pPane = this->pTipControl ? this->pTipControl : (this->iShownSquiggle >= 0 || this->iTipLength) ? this->pHost->MouseTip(false) : NULL;
	return (pPane && pPane->Parent()) ? Rect(pPane->FormX(), pPane->FormY(), pPane->Width(), pPane->Height()) : Rect();
}

void ScintillaEditor::OnMouseRests(Component *pSender)
{
	this->Rest.Stop();
	this->iRestPosition = this->HasChoices() ? -1 : this->Send(SCI_CHARPOSITIONFROMPOINTCLOSE, this->iMouseX, this->iMouseY);
	if(this->iRestPosition >= 0)
	{
		this->ShowSquiggleText(this->iRestPosition);
		if(this->iShownSquiggle < 0)
		{
			this->MouseRested.Raise(this);
		}
	}
}

void ScintillaEditor::ShowSquiggleText(long iPosition)
{
	SQUIGGLE eKind;
	const int iSquiggle = this->SquiggleAt(iPosition, &eKind);
	if(iSquiggle >= 0)
	{
		const EDITORHINT Tip = { this->pSquiggles[iSquiggle].sText, 0, 0, this->pSquiggles[iSquiggle].sNote };
		this->iShownSquiggle = this->PlaceTipText(&Tip, iPosition, this->Send(SCI_INDICATORSTART, FIRST_SQUIGGLE + eKind, iPosition)) ? iSquiggle : -1;
	}
}

void ScintillaEditor::ShowTip(const EDITORHINT *pTip, long iStart, long iLength)
{
	const long iRest = this->iRestPosition;
	this->HideTip();
	this->iRestPosition = iRest;
	if(iLength > 0 && this->PlaceTipText(pTip, (iRest >= iStart && iRest < iStart + iLength) ? iRest : iStart, iStart))
	{
		this->iTipStart = iStart;
		this->iTipLength = iLength;
	}
}

//Under the line of iPosition, or over it if there is no room. False without memory.
bool ScintillaEditor::PlaceTipText(const EDITORHINT *pTip, long iPosition, long iStart)
{
	Form *pForm = this->FindForm();
	HintPane *pPane = (this->pHost && pForm) ? this->pHost->MouseTip(true) : NULL;
	if(!pPane || !pPane->Set(pTip, iPosition))
	{
		return false;
	}
	const Rect rLine = this->TipLine(iPosition, iStart);
	const Rect rClient = pForm->ClientRect();
	int iPaneWidth;
	int iPaneHeight;
	pPane->Measure((rClient.iWidth < HINT_WIDTH) ? rClient.iWidth : HINT_WIDTH, &iPaneWidth, &iPaneHeight);
	Rect rPane(rLine.iX, rLine.Bottom() + HINT_GAP, iPaneWidth, iPaneHeight);
	const int iOver = rLine.iY - HINT_GAP - iPaneHeight;
	if((rPane.Bottom() > rClient.Bottom() || !rPane.Intersect(this->HintArea()).IsEmpty()) && iOver >= rClient.iY)
	{
		rPane.iY = iOver;
	}
	PlacePane(pPane, this, rPane);
	DisplayPane(pPane, this, true);
	return true;
}

Rect ScintillaEditor::TipLine(long iPosition, long iStart)
{
	//It can have started in a line before this one.
	const long iLine = this->Send(SCI_LINEFROMPOSITION, iPosition);
	const long iFrom = (this->Send(SCI_LINEFROMPOSITION, iStart) == iLine) ? iStart : iPosition;
	const int iLeft = (int)this->Send(SCI_POINTXFROMPOSITION, 0, iFrom);
	const int iTop = (int)this->Send(SCI_POINTYFROMPOSITION, 0, iPosition);
	const Rect rText = this->pHost->Area();
	return Rect(rText.iX + ((iLeft > 0) ? iLeft : 0), rText.iY + iTop, 0, (int)this->Send(SCI_TEXTHEIGHT, iLine));
}

void ScintillaEditor::ShowTip(Control *pControl, long iStart, long iLength)
{
	const long iRest = this->iRestPosition;
	this->HideTip();
	Form *pForm = this->FindForm();
	if(!this->pHost || !pForm || iLength <= 0)
	{
		return;
	}
	const Rect rClient = pForm->ClientRect();
	this->rTipLine = this->TipLine((iRest >= iStart && iRest < iStart + iLength) ? iRest : iStart, iStart);
	const int iUnder = rClient.Bottom() - this->rTipLine.Bottom();
	this->bTipOver = iUnder < TIP_ROOM && this->rTipLine.iY - rClient.iY > iUnder; //It stays on this side, also when it grows.
	this->pTipControl = pControl;
	this->iTipStart = iStart;
	this->iTipLength = iLength;
	this->iTipAway = 0;
	this->PlaceTip();
	DisplayPane(pControl, this, true);
	this->TipTimer.Start();
}

void ScintillaEditor::PlaceTip(void)
{
	Form *pForm = this->FindForm();
	if(!this->pTipControl || !pForm)
	{
		return;
	}
	const Rect rClient = pForm->ClientRect();
	const int iRoom = (this->bTipOver ? this->rTipLine.iY - rClient.iY : rClient.Bottom() - this->rTipLine.Bottom()) - HINT_GAP;
	const int iTipHeight = (this->pTipControl->Height() < iRoom) ? this->pTipControl->Height() : iRoom;
	//It rather gets narrower than that it moves to the left: what is under the mouse stays there.
	const int iRight = rClient.Right() - this->rTipLine.iX;
	const int iWidest = (iRight >= TIP_MIN_WIDTH) ? iRight : (rClient.iWidth < TIP_MIN_WIDTH) ? rClient.iWidth : TIP_MIN_WIDTH;
	const int iTipWidth = (this->pTipControl->Width() < iWidest) ? this->pTipControl->Width() : iWidest;
	const int iTop = this->bTipOver ? this->rTipLine.iY - HINT_GAP - iTipHeight : this->rTipLine.Bottom() + HINT_GAP;
	PlacePane(this->pTipControl, this, Rect(this->rTipLine.iX, iTop, iTipWidth, iTipHeight));
}

//Hides the control when the mouse has left it. On the way from the text to it, the mouse is on neither for a moment.
void ScintillaEditor::OnTipTimer(Component *pSender)
{
	if(!this->pTipControl)
	{
		this->TipTimer.Stop();
		return;
	}
	const bool bWanted = this->IsOnTip() || this->pTipControl->HasMouse() || this->pTipControl->HasFocus();
	this->iTipAway = bWanted ? 0 : this->iTipAway + 1;
	if(this->iTipAway >= TIP_AWAY || !this->IsShown())
	{
		this->HideTip();
	}
}

bool ScintillaEditor::IsOnTip(void)
{
	if(this->iMouseX < 0)
	{
		return false;
	}
	const long iPosition = (this->iShownSquiggle >= 0 || this->iTipLength) ? this->Send(SCI_CHARPOSITIONFROMPOINTCLOSE, this->iMouseX, this->iMouseY) : -1;
	return iPosition >= 0 && ((this->iShownSquiggle >= 0) ? this->SquiggleAt(iPosition) == this->iShownSquiggle
		: iPosition >= this->iTipStart && iPosition < this->iTipStart + this->iTipLength);
}

void ScintillaEditor::HideTip(void)
{
	this->Rest.Stop();
	this->iRestPosition = -1;
	if(this->pTipControl)
	{
		Control *pControl = this->pTipControl;
		const bool bFocused = pControl->HasFocus();
		this->pTipControl = NULL;
		this->iTipLength = 0;
		this->TipTimer.Stop();
		DisplayPane(pControl, this, false);
		if(bFocused)
		{
			(void)this->Focus();
		}
	}
	else if(this->iShownSquiggle >= 0 || this->iTipLength)
	{
		this->iShownSquiggle = -1;
		this->iTipLength = 0;
		DisplayPane(this->pHost->MouseTip(false), this, false);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Languages, colors and fonts:

bool ScintillaEditor::SetLanguage(const char *sName)
{
	const LANGUAGE *pLanguage = Languages::Find(sName);
	const bool bFound = this->pEngine && this->pEngine->SetLexer(pLanguage ? pLanguage->sLexer : sName);
	for(int iList = 0; pLanguage && iList < LANGUAGE_WORD_LISTS; iList++)
	{
		if(pLanguage->sWords[iList])
		{
			this->SetKeywords(iList, pLanguage->sWords[iList]);
		}
	}
	//It does not know what the compiler defines, so all parts of an #if have colors.
	this->Send(SCI_SETPROPERTY, (size_t)"lexer.cpp.track.preprocessor", "0");
	this->Send(SCI_SETPROPERTY, (size_t)"lexer.markdown.header.eolfill", "1"); //All of a header, not only the "#".
	this->Send(SCI_SETPROPERTY, (size_t)"lexer.sql.backticks.identifier", "1");
	this->Send(SCI_SETPROPERTY, (size_t)"lexer.json.allow.comments", "1");
	this->Send(SCI_SETPROPERTY, (size_t)"lexer.json.escape.sequence", "1");
	this->Send(SCI_SETPROPERTY, (size_t)"fold", "1");
	this->Send(SCI_SETPROPERTY, (size_t)"fold.comment", "1");
	this->Send(SCI_SETPROPERTY, (size_t)"fold.html", "1");
	this->Send(SCI_SETPROPERTY, (size_t)"fold.compact", "0"); //The empty lines after a block are not a part of it.
	if(pLanguage && pLanguage->sProperty)
	{
		this->Send(SCI_SETPROPERTY, (size_t)pLanguage->sProperty, "1");
	}

	const char *sKinds = bFound ? Languages::Styles((int)this->Send(SCI_GETLEXER)) : NULL;
	for(int iStyle = 0; iStyle < SCINTILLA_STYLES; iStyle++)
	{
		uint uColor = COLOR_TEXT;
		switch((sKinds && *sKinds) ? *sKinds++ : '.')
		{
			case 'c': uColor = COLOR_SYNTAX_COMMENT; break;
			case 's': uColor = COLOR_SYNTAX_STRING; break;
			case 'n': uColor = COLOR_SYNTAX_NUMBER; break;
			case 'k': uColor = COLOR_SYNTAX_KEYWORD; break;
			case 'i': uColor = COLOR_SYNTAX_NAME; break;
			case 'e': uColor = COLOR_ERROR; break;
		}
		this->uStyleFore[iStyle] = uColor;
		this->uStyleBack[iStyle] = COLOR_CONTENT;
		this->bStyleBold[iStyle] = false;
	}
	this->uStyleFore[STYLE_LINENUMBER] = COLOR_GRAY_TEXT;
	this->uStyleBack[STYLE_LINENUMBER] = COLOR_FACE;
	this->uStyleBack[STYLE_BRACELIGHT] = COLOR_SELECT_DIM;
	this->uStyleFore[STYLE_BRACEBAD] = COLOR_ERROR;
	this->uStyleFore[STYLE_INDENTGUIDE] = COLOR_LINE;
	this->uStyleBack[STYLE_CALLTIP] = COLOR_FACE;
	this->ApplyStyles();
	return bFound || !sName;
}

const char *ScintillaEditor::LanguageOfFile(const char *sFileName)
{
	const LANGUAGE *pLanguage = Languages::FindByFile(sFileName);
	return pLanguage ? pLanguage->sName : NULL;
}

void ScintillaEditor::SetKeywords(int iList, const char *sWords)
{
	this->Send(SCI_SETKEYWORDS, iList, sWords);
}

void ScintillaEditor::SetFont(const Font *pFont)
{
	this->pFont = pFont;
	this->ApplyStyles();
}

void ScintillaEditor::SetStyleColors(int iStyle, uint uFore, uint uBack)
{
	if(iStyle >= 0 && iStyle < SCINTILLA_STYLES)
	{
		this->uStyleFore[iStyle] = uFore;
		this->uStyleBack[iStyle] = uBack;
		this->ApplyStyles();
	}
}

void ScintillaEditor::SetStyleBold(int iStyle, bool bBold)
{
	if(iStyle >= 0 && iStyle < SCINTILLA_STYLES)
	{
		this->bStyleBold[iStyle] = bBold;
		this->ApplyStyles();
	}
}

//The colors of Scintilla have red in the lowest byte, and the elements also have how opaque they are in the highest one.
static long ScintillaColor(uint uColor)
{
	uColor = Theme::Color(uColor);
	return ((uColor & 0xFF) << 16) | (uColor & 0xFF00) | ((uColor >> 16) & 0xFF);
}

static long ElementColor(uint uColor)
{
	return 0xFF000000L | ScintillaColor(uColor);
}

//Another number when the user chose another theme.
uint ScintillaEditor::ThemeSum(void)
{
	uint uSum = 1;
	for(uint uColor = 0; uColor < THEME_COLOR_COUNT; uColor++)
	{
		uSum = uSum * 31 + Theme::Value(uColor);
	}
	return uSum;
}

//Scintilla does not know the colors of the theme by name, so it gets all of them again when the theme changes.
void ScintillaEditor::ApplyStyles(void)
{
	const Font *pDrawFont = this->pFont ? this->pFont : Painter::FixedFont();
	this->Send(SCI_STYLESETFONT, STYLE_DEFAULT, pDrawFont ? pDrawFont->Name() : ""); //No name is the font of the BIOS.
	this->Send(SCI_STYLESETSIZE, STYLE_DEFAULT, pDrawFont ? pDrawFont->Size() : FONT_MIN_SIZE);
	this->Send(SCI_STYLESETFORE, STYLE_DEFAULT, ScintillaColor(this->uStyleFore[STYLE_DEFAULT]));
	this->Send(SCI_STYLESETBACK, STYLE_DEFAULT, ScintillaColor(this->uStyleBack[STYLE_DEFAULT]));
	this->Send(SCI_STYLESETBOLD, STYLE_DEFAULT, this->bStyleBold[STYLE_DEFAULT]);
	this->Send(SCI_STYLECLEARALL);
	for(int iStyle = 0; iStyle < SCINTILLA_STYLES; iStyle++)
	{
		if(this->uStyleFore[iStyle] != this->uStyleFore[STYLE_DEFAULT])
		{
			this->Send(SCI_STYLESETFORE, iStyle, ScintillaColor(this->uStyleFore[iStyle]));
		}
		if(this->uStyleBack[iStyle] != this->uStyleBack[STYLE_DEFAULT])
		{
			this->Send(SCI_STYLESETBACK, iStyle, ScintillaColor(this->uStyleBack[iStyle]));
		}
		if(this->bStyleBold[iStyle] != this->bStyleBold[STYLE_DEFAULT])
		{
			this->Send(SCI_STYLESETBOLD, iStyle, this->bStyleBold[iStyle]);
		}
	}
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_TEXT, ElementColor(COLOR_SELECT_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_BACK, ElementColor(COLOR_SELECT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_TEXT, ElementColor(COLOR_SELECT_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_ADDITIONAL_BACK, ElementColor(COLOR_SELECT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_TEXT, ElementColor(COLOR_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_SELECTION_INACTIVE_BACK, ElementColor(COLOR_SELECT_DIM));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET, ElementColor(COLOR_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_ADDITIONAL, ElementColor(COLOR_GRAY_TEXT));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, ElementColor(COLOR_CURRENT_LINE));
	this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_WHITE_SPACE, ElementColor(COLOR_GRAY_TEXT));
	this->Send(SCI_SETEDGECOLOUR, ScintillaColor(COLOR_LINE));
	this->bCursorLine = true;
	this->UpdateCursorLine();
	for(uint uFold = 0; uFold < sizeof(gFolds) / sizeof(gFolds[0]); uFold++)
	{
		this->Send(SCI_MARKERSETFORE, gFolds[uFold].iMark, ScintillaColor(COLOR_CONTENT));
		this->Send(SCI_MARKERSETBACK, gFolds[uFold].iMark, ScintillaColor(COLOR_GRAY_TEXT));
	}
	for(int iMark = 0; iMark < LINEMARK_COUNT; iMark++)
	{
		this->Send(SCI_MARKERSETFORE, iMark, ScintillaColor(gMarks[iMark].uColor));
		this->Send(SCI_MARKERSETBACK, iMark, ScintillaColor(gMarks[iMark].uColor));
	}
	for(int iMark = 0; iMark < LINE_MARKS; iMark++)
	{
		this->Send(SCI_MARKERSETBACK, MARK_LINE + iMark, ScintillaColor(gLineMarks[iMark].uColor));
	}
	this->Send(SCI_INDICSETFORE, LINK_INDICATOR, ScintillaColor(COLOR_LINK));
	this->Send(SCI_INDICSETFORE, FIRST_SQUIGGLE + SQUIGGLE_WARNING, ScintillaColor(COLOR_MARK_WARNING));
	this->Send(SCI_INDICSETFORE, FIRST_SQUIGGLE + SQUIGGLE_ERROR, ScintillaColor(COLOR_MARK_ERROR));
	//SCI_STYLECLEARALL gave the call tip its own colors.
	this->Send(SCI_CALLTIPUSESTYLE, TAB_SIZE);
	this->Send(SCI_CALLTIPSETFORE, ScintillaColor(this->uStyleFore[STYLE_CALLTIP]));
	this->Send(SCI_CALLTIPSETBACK, ScintillaColor(this->uStyleBack[STYLE_CALLTIP]));
	this->Send(SCI_CALLTIPSETFOREHLT, ScintillaColor(COLOR_SYNTAX_KEYWORD));
	this->Send(SCI_SETFOLDMARGINCOLOUR, true, ScintillaColor(COLOR_FACE));
	this->Send(SCI_SETFOLDMARGINHICOLOUR, true, ScintillaColor(COLOR_FACE));
	this->uThemeSum = this->ThemeSum();
	this->iNumberDigits = 0;
	this->UpdateNumberWidth();
}

//For Scintilla the color of the line with the cursor hides the one of a mark, but where a debugger has stopped is more important.
void ScintillaEditor::UpdateCursorLine(void)
{
	const bool bBefore = this->bAsking;
	this->bAsking = true;
	const bool bShow = this->bWantCursorLine && !(this->Mark(this->CursorLine()) & (LINEMARK_CURRENT | LINEMARK_CALLER));
	if(bShow != this->bCursorLine)
	{
		this->bCursorLine = bShow;
		if(bShow)
		{
			this->Send(SCI_SETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK, ElementColor(COLOR_CURRENT_LINE));
		}
		else{
			this->Send(SCI_RESETELEMENTCOLOUR, SC_ELEMENT_CARET_LINE_BACK);
		}
	}
	this->bAsking = bBefore;
}

void ScintillaEditor::SetLineNumbers(bool bShow)
{
	this->bLineNumbers = bShow;
	this->iNumberDigits = 0;
	this->Send(SCI_SETMARGINWIDTHN, NUMBER_MARGIN, 0);
	this->UpdateNumberWidth();
}

void ScintillaEditor::SetFolding(bool bShow)
{
	this->bFolding = bShow;
	if(!bShow)
	{
		this->Send(SCI_FOLDALL, SC_FOLDACTION_EXPAND); //Nobody could open it any more.
	}
	this->Send(SCI_SETMARGINWIDTHN, FOLD_MARGIN, bShow ? FOLDS_WIDTH : 0);
}

void ScintillaEditor::SetCursorLine(bool bShow)
{
	this->bWantCursorLine = bShow;
	this->UpdateCursorLine();
}

//When the last line gets another number of digits.
void ScintillaEditor::UpdateNumberWidth(void)
{
	if(!this->bLineNumbers)
	{
		return;
	}
	const bool bBefore = this->bAsking;
	this->bAsking = true;
	int iDigits = 1;
	for(int iLines = this->LineCount(); iLines >= 10; iLines /= 10)
	{
		iDigits++;
	}
	iDigits = (iDigits < MIN_DIGITS) ? MIN_DIGITS : iDigits;
	if(iDigits != this->iNumberDigits)
	{
		this->iNumberDigits = iDigits;
		this->Send(SCI_SETMARGINWIDTHN, NUMBER_MARGIN, iDigits * this->Send(SCI_TEXTWIDTH, STYLE_LINENUMBER, "9") + 2 * TEXT_MARGIN);
	}
	this->bAsking = bBefore;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The control:

Rect ScintillaEditor::TextArea(void)
{
	const int iInsideWidth = this->iWidth - 2 * BORDER - SCROLLBAR_SIZE;
	const int iInsideHeight = this->iHeight - 2 * BORDER - SCROLLBAR_SIZE;
	return Rect(BORDER, BORDER, (iInsideWidth > 0) ? iInsideWidth : 0, (iInsideHeight > 0) ? iInsideHeight : 0);
}

void ScintillaEditor::Layout(void)
{
	const Rect rText = this->TextArea();
	this->VBar.SetBounds(rText.Right(), rText.iY, SCROLLBAR_SIZE, rText.iHeight);
	this->HBar.SetBounds(rText.iX, rText.Bottom(), rText.iWidth, SCROLLBAR_SIZE);
	this->HBar.SetSmallChange(CHAR_WIDTH);
	if(this->pEngine)
	{
		this->pEngine->Resized();
	}
}

void ScintillaEditor::OnResize(void)
{
	this->Layout();
	Control::OnResize();
}

void ScintillaEditor::OnFontChanged(void)
{
	this->ApplyStyles();
	Control::OnFontChanged();
}

void ScintillaEditor::OnVerticalScroll(Component *pSender)
{
	this->HideTip();
	if(this->pEngine)
	{
		this->pEngine->ScrollToLine(this->VBar.Value());
	}
}

void ScintillaEditor::OnHorizontalScroll(Component *pSender)
{
	this->HideTip();
	this->Send(SCI_SETXOFFSET, this->HBar.Value());
}

//Called when Scintilla has done something, also when that was nothing. It can be called again by the handlers.
void ScintillaEditor::Settled(void)
{
	if(!this->pEngine || this->bAsking)
	{
		return; //It is being made or deleted, or it was only asked something.
	}
	this->bAsking = true;
	const long iCursor = this->pEngine->Send(SCI_GETCURRENTPOS, 0, 0);
	const long iAnchor = this->pEngine->Send(SCI_GETANCHOR, 0, 0);
	const bool bOverwrite = this->Overwrite();
	this->bAsking = false;
	const bool bMoved = iCursor != this->iLastCursor || iAnchor != this->iLastAnchor || bOverwrite != this->bLastOverwrite;
	const bool bChanged = this->bTextChanged;
	const bool bClicked = this->bMarkClicked;
	const char cTyped = this->cTyping;
	this->iLastCursor = iCursor;
	this->iLastAnchor = iAnchor;
	this->bLastOverwrite = bOverwrite;
	this->bTextChanged = false;
	this->bMarkClicked = false;
	this->cTyping = '\0';
	if(bChanged)
	{
		this->HideTip();
	}
	if(bChanged || this->iNumberDigits == 0)
	{
		this->UpdateNumberWidth();
	}
	if(bChanged || bMoved)
	{
		this->UpdateCursorLine();
	}
	this->PlaceHint();
	this->cTyped = cTyped;
	if(bChanged)
	{
		this->Changed.Raise(this);
	}
	if(cTyped)
	{
		this->cTyped = cTyped; //The handler can have changed the text too.
		this->Typed.Raise(this);
	}
	this->cTyped = '\0';
	if(bChanged || bMoved)
	{
		this->CursorMoved.Raise(this);
	}
	if(bClicked)
	{
		this->MarkClicked.Raise(this);
	}
}

void ScintillaEditor::OnPaint(Painter *pPainter)
{
	const Rect rText = this->TextArea();
	const bool bFocused = this->ShowsFocus();
	pPainter->DrawRect(0, 0, this->iWidth, this->iHeight, bFocused ? COLOR_SELECT : COLOR_BORDER);
	pPainter->FillRect(rText.Right(), rText.Bottom(), SCROLLBAR_SIZE, SCROLLBAR_SIZE, COLOR_FACE); //The corner between the scroll bars.
	if(!this->pEngine)
	{
		pPainter->FillRect(rText, COLOR_CONTENT);
		return;
	}
	this->pEngine->SetFocused(bFocused); //The form can have become inactive, with the focus still here.
	if(this->ThemeSum() != this->uThemeSum)
	{
		this->ApplyStyles();
	}

	const Rect rForm = Rect(this->FormX(), this->FormY(), 0, 0);
	const Rect rBefore = pPainter->Clip();
	const Rect rClip = rBefore.Intersect(rText);
	if(!rClip.IsEmpty())
	{
		pPainter->SetOrigin(rForm.iX + rText.iX, rForm.iY + rText.iY);
		pPainter->SetClip(rClip.Offset(rForm.iX, rForm.iY));
		this->pEngine->Paint(pPainter, rClip.Offset(-rText.iX, -rText.iY));
		pPainter->SetOrigin(rForm.iX, rForm.iY);
		pPainter->SetClip(rBefore.Offset(rForm.iX, rForm.iY));
	}
	if(!this->Enabled())
	{
		pPainter->BlendRect(rText, COLOR_FACE, 128);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

ContextMenu *ScintillaEditor::ClickMenu(void)
{
	if(this->GetContextMenu())
	{
		return this->GetContextMenu();
	}
	if(!this->pEditMenu)
	{
		this->pEditMenu = new(std::nothrow) EditMenu(this);
	}
	return this->pEditMenu;
}

void ScintillaEditor::OnMouseDown(const MOUSEEVENT *pMouse)
{
	this->HideTip();
	if(this->pEngine && (pMouse->uChanged & (MOUSEBUTTON_LEFT | MOUSEBUTTON_RIGHT)))
	{
		this->pEngine->Mouse((pMouse->uChanged & MOUSEBUTTON_LEFT) ? MOUSEACTION_DOWN : MOUSEACTION_RIGHT, pMouse->iX - BORDER, pMouse->iY - BORDER, pMouse->uModifiers);
	}
}

void ScintillaEditor::OnMouseMove(const MOUSEEVENT *pMouse)
{
	if(this->pEngine)
	{
		this->pEngine->Mouse(MOUSEACTION_MOVE, pMouse->iX - BORDER, pMouse->iY - BORDER, pMouse->uModifiers);
	}
	if(pMouse->iX - BORDER != this->iMouseX || pMouse->iY - BORDER != this->iMouseY)
	{
		this->iMouseX = pMouse->iX - BORDER;
		this->iMouseY = pMouse->iY - BORDER;
		if(!this->IsOnTip())
		{
			if(this->pTipControl)
			{
				this->iRestPosition = -1; //The mouse can be on its way to it, see OnTipTimer().
			}
			else{
				this->HideTip();
			}
			if(!pMouse->uButtons)
			{
				this->Rest.Start();
			}
		}
	}
}

void ScintillaEditor::OnMouseUp(const MOUSEEVENT *pMouse)
{
	if(this->pEngine && (pMouse->uChanged & MOUSEBUTTON_LEFT))
	{
		this->pEngine->Mouse(MOUSEACTION_UP, pMouse->iX - BORDER, pMouse->iY - BORDER, pMouse->uModifiers);
	}
}

void ScintillaEditor::OnMouseLeave(void)
{
	if(this->pTipControl)
	{
		this->Rest.Stop();
		this->iRestPosition = -1;
	}
	else{
		this->HideTip();
	}
	this->iMouseX = -1;
	if(this->pEngine)
	{
		this->pEngine->Mouse(MOUSEACTION_LEAVE, 0, 0, 0);
	}
}

bool ScintillaEditor::OnMouseWheel(const MOUSEEVENT *pMouse)
{
	this->HideTip();
	if(pMouse->uModifiers & KEYMOD_CTRL)
	{
		this->Send((pMouse->iWheel < 0) ? SCI_ZOOMIN : SCI_ZOOMOUT);
	}
	else if(this->pEngine)
	{
		this->pEngine->ScrollToLine(this->VBar.Value() + pMouse->iWheel * Application::Prefs()->WheelLines());
	}
	return true;
}

bool ScintillaEditor::OnKeyDown(const KEYPRESS *pKey)
{
	const bool bTip = this->pTipControl != NULL;
	this->HideTip();
	if(bTip && pKey->uKey == KEY_ESCAPE)
	{
		return true;
	}
	if(pKey->uKey == KEY_RETURN && !(pKey->uModifiers & (KEYMOD_CTRL | KEYMOD_ALT)) && this->NewLine())
	{
		return true;
	}
	if(pKey->uKey == KEY_ESCAPE && this->HasHint() && !this->HasChoices())
	{
		this->HideHint();
		return true;
	}
	return this->pEngine && this->pEngine->Key(pKey);
}

void ScintillaEditor::OnGotFocus(void)
{
	this->Invalidate();
	Control::OnGotFocus();
}

void ScintillaEditor::OnLostFocus(void)
{
	if(this->pEngine)
	{
		this->pEngine->SetFocused(false);
	}
	this->HideHint();
	this->Invalidate();
	Control::OnLostFocus();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void ScintillaEditor::ReservedScintillaEditor1(void) {}
void ScintillaEditor::ReservedScintillaEditor2(void) {}
void ScintillaEditor::ReservedScintillaEditor3(void) {}
void ScintillaEditor::ReservedScintillaEditor4(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

uint ScintillaEditor::PointerAt(int , int )
{
	return POINTER_IBEAM;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
