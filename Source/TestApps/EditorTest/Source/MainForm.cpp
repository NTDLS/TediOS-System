////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _EDITORTEST_MAINFORM_CPP_
#define _EDITORTEST_MAINFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm, see MainForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "MainForm.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FOLD_MARGIN		2
#define FOLD_WIDTH		16
#define MAX_FILE		(64 * 1024 * 1024)

static const char *sSample =
	"//An example, to try the editor with.\n"
	"#include \"../../../Common/Forms/Forms.h\"\n"
	"\n"
	"/*\n"
	"    A comment of more than one line.\n"
	"*/\n"
	"class Counter {\n"
	"public:\n"
	"\tCounter(void) { this->iCount = 0; }\n"
	"\n"
	"\tint Next(const char *sName)\n"
	"\t{\n"
	"\t\tif(strcmp(sName, \"nothing\") == 0)\n"
	"\t\t{\n"
	"\t\t\treturn 0x1F;\n"
	"\t\t}\n"
	"\t\treturn ++this->iCount;\n"
	"\t}\n"
	"\n"
	"private:\n"
	"\tint iCount;\n"
	"};\n";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MainForm::MainForm(void)
{
	this->Editor.CursorMoved.Add(this, &MainForm::OnCursorMoved);
	this->Editor.Changed.Add(this, &MainForm::OnChanged);
	this->Editor.Notified.Add(this, &MainForm::OnNotified);
	this->Editor.SetLanguage("cpp");
	this->Editor.SetLineNumbers(true);
	this->Editor.Send(SCI_SETMULTIPLESELECTION, true);
	this->Editor.Send(SCI_SETADDITIONALSELECTIONTYPING, true);
	this->Editor.Send(SCI_SETINDENTATIONGUIDES, SC_IV_LOOKBOTH);
	this->Editor.Send(SCI_SETMARGINTYPEN, FOLD_MARGIN, SC_MARGIN_SYMBOL);
	this->Editor.Send(SCI_SETMARGINMASKN, FOLD_MARGIN, (long)SC_MASK_FOLDERS);
	this->Editor.Send(SCI_SETMARGINSENSITIVEN, FOLD_MARGIN, true);
	this->Editor.Send(SCI_SETAUTOMATICFOLD, SC_AUTOMATICFOLD_SHOW | SC_AUTOMATICFOLD_CLICK | SC_AUTOMATICFOLD_CHANGE);
	static const int iMarks[7][2] = { { SC_MARKNUM_FOLDEROPEN, SC_MARK_BOXMINUS }, { SC_MARKNUM_FOLDER, SC_MARK_BOXPLUS }, { SC_MARKNUM_FOLDERSUB, SC_MARK_VLINE },
		{ SC_MARKNUM_FOLDERTAIL, SC_MARK_LCORNER }, { SC_MARKNUM_FOLDEREND, SC_MARK_BOXPLUSCONNECTED }, { SC_MARKNUM_FOLDEROPENMID, SC_MARK_BOXMINUSCONNECTED },
		{ SC_MARKNUM_FOLDERMIDTAIL, SC_MARK_TCORNER } };
	for(int iMark = 0; iMark < 7; iMark++)
	{
		this->Editor.Send(SCI_MARKERDEFINE, iMarks[iMark][0], iMarks[iMark][1]);
		this->Editor.Send(SCI_MARKERSETFORE, iMarks[iMark][0], 0xFFFFFF);
		this->Editor.Send(SCI_MARKERSETBACK, iMarks[iMark][0], 0x808080);
	}
	this->OnFolding(NULL);
	this->Editor.LoadText(sSample, strlen(sSample));
	this->UpdateItems();
	this->Editor.Focus();
}

void MainForm::Load(const char *sPath)
{
	char sWhy[TEXTFILE_WHY_SIZE];
	if(!this->Editor.LoadFile(sPath, MAX_FILE, sWhy))
	{
		MessageBox::Show(this, sWhy, "Open", MB_OK, ICON_ERROR);
		return;
	}
	this->Editor.SetLanguage(ScintillaEditor::LanguageOfFile(sPath));
	this->SetText(sPath);
}

int MainForm::SelfTest(void)
{
	return RunSelfTest(this, &this->Editor);
}

void MainForm::UpdateItems(void)
{
	this->NumbersItem->SetChecked(this->Editor.LineNumbers());
	this->FoldingItem->SetChecked(this->Editor.Send(SCI_GETMARGINWIDTHN, FOLD_MARGIN) != 0);
	this->WrapItem->SetChecked(this->Editor.Send(SCI_GETWRAPMODE) != SC_WRAP_NONE);
	this->SpacesItem->SetChecked(this->Editor.Send(SCI_GETVIEWWS) != SCWS_INVISIBLE);
	this->ReadOnlyItem->SetChecked(this->Editor.ReadOnly());
	this->EnabledItem->SetChecked(this->Editor.Enabled());
}

void MainForm::OnNumbers(Component *pSender)
{
	this->Editor.SetLineNumbers(!this->Editor.LineNumbers());
	this->UpdateItems();
}

void MainForm::OnFolding(Component *pSender)
{
	this->Editor.Send(SCI_SETMARGINWIDTHN, FOLD_MARGIN, this->Editor.Send(SCI_GETMARGINWIDTHN, FOLD_MARGIN) ? 0 : FOLD_WIDTH);
	this->UpdateItems();
}

void MainForm::OnWrap(Component *pSender)
{
	this->Editor.Send(SCI_SETWRAPMODE, this->Editor.Send(SCI_GETWRAPMODE) ? SC_WRAP_NONE : SC_WRAP_WORD);
	this->UpdateItems();
}

void MainForm::OnSpaces(Component *pSender)
{
	this->Editor.Send(SCI_SETVIEWWS, this->Editor.Send(SCI_GETVIEWWS) ? SCWS_INVISIBLE : SCWS_VISIBLEALWAYS);
	this->UpdateItems();
}

void MainForm::OnReadOnly(Component *pSender)
{
	this->Editor.SetReadOnly(!this->Editor.ReadOnly());
	this->UpdateItems();
}

void MainForm::OnEnabled(Component *pSender)
{
	this->Editor.SetEnabled(!this->Editor.Enabled());
	this->UpdateItems();
}

void MainForm::OnFont(Component *pSender)
{
	FontDialog Dialog;
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->Editor.SetFont(Dialog.SelectedFont());
	}
}

void MainForm::OnComplete(Component *pSender)
{
	const long iCursor = this->Editor.CursorPosition();
	this->Editor.Send(SCI_AUTOCSHOW, iCursor - this->Editor.Send(SCI_WORDSTARTPOSITION, iCursor, true),
		"Count Counter Next iCount print printf private protected public return sName strcmp strcpy strlen");
}

void MainForm::OnTip(Component *pSender)
{
	this->Editor.Send(SCI_CALLTIPSHOW, this->Editor.CursorPosition(), "int strcmp(const char *s1, const char *s2)\n0 when they are the same.");
	this->Editor.Send(SCI_CALLTIPSETHLT, 11, 25);
}

void MainForm::OnFind(Component *pSender)
{
	char sFind[64] = "";
	bool bWrapped;
	if(InputBox::Show(this, "Find:", TOS_APP_NAME, sFind, sizeof(sFind)) && !this->Editor.Find(sFind, &bWrapped))
	{
		this->Status.SetText("It is not in the text.");
	}
}

void MainForm::OnSquiggle(Component *pSender)
{
	const long iStart = this->Editor.Send(SCI_GETSELECTIONSTART);
	this->Editor.Send(SCI_INDICSETSTYLE, INDICATOR_CONTAINER, INDIC_SQUIGGLE);
	this->Editor.Send(SCI_INDICSETFORE, INDICATOR_CONTAINER, 0x0000FF);
	this->Editor.Send(SCI_SETINDICATORCURRENT, INDICATOR_CONTAINER);
	this->Editor.Send(SCI_INDICATORFILLRANGE, iStart, this->Editor.Send(SCI_GETSELECTIONEND) - iStart);
}

void MainForm::OnSelfTest(Component *pSender)
{
	this->SelfTest();
}

void MainForm::OnCursorMoved(Component *pSender)
{
	char sText[64];
	snprintf(sText, sizeof(sText), "Ln %d, Col %d", this->Editor.CursorLine() + 1, this->Editor.CursorColumn() + 1);
	this->Status.SetPanelText(this->PositionPanel, sText);
}

void MainForm::OnChanged(Component *pSender)
{
	this->Status.SetPanelText(this->ChangePanel, this->Editor.IsModified() ? "Changed" : "");
}

//Displays what was clicked in the call tip, or chosen from the list.
void MainForm::OnNotified(Component *pSender)
{
	const SCNotification *pWhat = this->Editor.Notification();
	char sText[96];
	if(pWhat->nmhdr.code == SCN_AUTOCCOMPLETED)
	{
		snprintf(sText, sizeof(sText), "Chosen: %s", pWhat->text);
		this->Status.SetText(sText);
	}
	else if(pWhat->nmhdr.code == SCN_CALLTIPCLICK)
	{
		this->Status.SetText("The call tip was clicked.");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
