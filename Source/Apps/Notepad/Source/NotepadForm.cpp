////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NOTEPAD_NOTEPADFORM_CPP_
#define _NOTEPAD_NOTEPADFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    NotepadForm, see NotepadForm.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/Utf8.H"
#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"
#include "Common/Application/API.h"

#include "NotepadForm.h"
#include "TOSVersion.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static const char *sKeysText =
	"Arrows, Home, End, PgUp and PgDn move, Ctrl+Left and Ctrl+Right by words, Ctrl+Home and Ctrl+End to the ends. "
	"Hold Shift to select.\n"
	"\n"
	"Ctrl+X, Ctrl+C and Ctrl+V cut, copy and paste. Shift+Del, Ctrl+Ins and Shift+Ins do it too. "
	"Ctrl+Z undoes, Ctrl+Y redoes. Tab and Shift+Tab indent the selected lines. Ins switches between inserting and "
	"overwriting.\n"
	"\n"
	"Ctrl+F finds, F3 finds the next, Ctrl+H replaces, Ctrl+G goes to a line. Ctrl+N, Ctrl+O and Ctrl+S: new, open "
	"and save.\n"
	"\n"
	"Alt and the underlined letter opens a menu, so does F10. A double click selects a word.";

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

NotepadForm::NotepadForm(void)
{
	this->sPath[0] = '\0';
	this->sFind[0] = '\0';
	this->sReplace[0] = '\0';
	this->bWasModified = false;
	this->LoadFont();
	this->Editor.Focus();

	this->UpdateTitle();
	this->OnCursorMoved(this);
	this->FilesDropped.Add(this, &NotepadForm::OnFilesDropped);
}

void NotepadForm::Start(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(sPath[0] && FullPath(sPath, sFull))
	{
		this->LoadFile(sFull, true);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The title and the status bar:

const char *NotepadForm::FileName(void)
{
	if(this->sPath[0] == '\0')
	{
		return "Untitled";
	}
	const char *sName = this->sPath;
	for(const char *sPos = this->sPath; *sPos; sPos++)
	{
		if(*sPos == '\\')
		{
			sName = sPos + 1;
		}
	}
	return sName;
}

void NotepadForm::UpdateTitle(void)
{
	char sTitle[FILE_MAX_NAME + 16];
	this->bWasModified = this->Editor.IsModified();
	snprintf(sTitle, sizeof(sTitle), "%s%s - Notepad", this->bWasModified ? "*" : "", this->FileName());
	this->SetText(sTitle);
}

void NotepadForm::SetStatus(const char *sText)
{
	this->Status.SetText(sText);
}

void NotepadForm::Error(const char *sCaption, const char *sText)
{
	MessageBox::Show(this, sText, sCaption, MB_OK, ICON_ERROR);
}

void NotepadForm::OnCursorMoved(Component *pSender)
{
	const TEXTPOS Cursor = this->Editor.CursorPosition();
	char sText[48];
	//The column of the editor is a byte of UTF-8, the one that the user sees counts characters.
	const int iColumn = (int)Utf8Length(this->Editor.Document()->LineText(Cursor.iLine), Cursor.iColumn);
	snprintf(sText, sizeof(sText), "Ln %d, Col %d", Cursor.iLine + 1, iColumn + 1);
	this->Status.SetPanelText(this->PositionPanel, sText);
	this->Status.SetPanelText(this->ModePanel, this->Editor.Overwrite() ? "OVR" : "INS");
}

void NotepadForm::OnChanged(Component *pSender)
{
	if(this->Editor.IsModified() != this->bWasModified)
	{
		this->UpdateTitle();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files:

bool NotepadForm::OnClosing(void)
{
	return this->AskToSave();
}

bool NotepadForm::AskToSave(void)
{
	if(!this->Editor.IsModified())
	{
		return true;
	}
	char sText[FILE_MAX_NAME + 48];
	snprintf(sText, sizeof(sText), "Save the changes to %s?", this->FileName());
	switch(MessageBox::Show(this, sText, "Notepad", MB_YESNOCANCEL, ICON_QUESTION))
	{
		case DIALOG_YES:	return this->sPath[0] ? this->SaveFile(this->sPath) : this->SaveAs();
		case DIALOG_NO:		return true;
		default:			return false;
	}
}

bool NotepadForm::LoadFile(const char *sPath, bool bNewIfMissing)
{
	char sText[TEXTFILE_WHY_SIZE];
	SYSFILEINFO Info;
	const bool bNew = bNewIfMissing && !FileSystem::GetFileInfo(sPath, &Info);
	if(bNew)
	{
		//A name that does not exist yet is a new file, saved there.
		this->Editor.LoadText("", 0);
	}
	else if(!TextFile::Load(&this->Editor, sPath, NOTEPAD_MAX_FILE_SIZE, sText))
	{
		if(this->Editor.Document()->LineCount() == 1 && this->Editor.Document()->LineLength(0) == 0)
		{
			this->sPath[0] = '\0'; //Without memory the text is gone: it must not replace the file that was open.
		}
		this->UpdateTitle();
		this->Error("Open", sText);
		return false;
	}
	strcpy(this->sPath, sPath);
	this->UpdateTitle();
	snprintf(sText, sizeof(sText), "%d lines.", this->Editor.Document()->LineCount());
	this->SetStatus(bNew ? "A new file." : sText);
	return true;
}

bool NotepadForm::SaveFile(const char *sPath)
{
	char sText[TEXTFILE_WHY_SIZE];
	uint uBytes;
	if(!TextFile::Save(&this->Editor, sPath, sText, &uBytes))
	{
		this->Error("Save", sText);
		return false;
	}
	if(this->sPath != sPath)
	{
		strcpy(this->sPath, sPath);
	}
	this->UpdateTitle();
	snprintf(sText, sizeof(sText), "Saved %s, %u bytes.", this->FileName(), uBytes);
	this->SetStatus(sText);
	return true;
}

bool NotepadForm::SaveAs(void)
{
	SaveFileDialog Dialog;
	Dialog.SetExtensions(".txt;*");
	Dialog.SetDefaultExtension(".txt");
	if(this->sPath[0])
	{
		char sDirectory[APPLICATION_MAX_PATH];
		strcpy(sDirectory, this->sPath);
		char *pLast = NULL;
		for(char *pPos = sDirectory; *pPos; pPos++)
		{
			pLast = (*pPos == '\\') ? pPos : pLast;
		}
		if(pLast)
		{
			pLast[1] = '\0';
			Dialog.SetDirectory(sDirectory);
		}
	}
	Dialog.SetFileName(this->sPath[0] ? this->FileName() : "Untitled.txt");
	if(Dialog.ShowDialog(this) != DIALOG_OK)
	{
		return false;
	}
	return this->SaveFile(Dialog.FileName()); //The dialog asked before replacing a file.
}

void NotepadForm::OnNew(Component *pSender)
{
	if(this->AskToSave())
	{
		this->Editor.LoadText("", 0);
		this->sPath[0] = '\0';
		this->UpdateTitle();
		this->SetStatus("A new file.");
	}
}

//Files that were dropped on the form: the first one is opened.
void NotepadForm::OnFilesDropped(Component *pSender)
{
	char sPath[APPLICATION_MAX_PATH];
	strncpy(sPath, this->DragFiles()[0], APPLICATION_MAX_PATH - 1);
	sPath[APPLICATION_MAX_PATH - 1] = 0;
	if(this->AskToSave())
	{
		this->LoadFile(sPath, false);
	}
}

void NotepadForm::OnOpen(Component *pSender)
{
	if(!this->AskToSave())
	{
		return;
	}
	OpenFileDialog Dialog;
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->LoadFile(Dialog.FileName(), false);
	}
}

void NotepadForm::OnSave(Component *pSender)
{
	if(this->sPath[0])
	{
		this->SaveFile(this->sPath);
	}
	else{
		this->SaveAs();
	}
}

void NotepadForm::OnSaveAs(Component *pSender)
{
	this->SaveAs();
}

void NotepadForm::OnExit(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Edit:

void NotepadForm::OnEditOpening(Component *pSender)
{
	const bool bSelection = this->Editor.HasSelection();
	this->UndoItem->SetEnabled(this->Editor.CanUndo());
	this->RedoItem->SetEnabled(this->Editor.CanRedo());
	this->CutItem->SetEnabled(bSelection);
	this->CopyItem->SetEnabled(bSelection);
	this->PasteItem->SetEnabled(Clipboard::HasText());
	this->TextCutItem->SetEnabled(bSelection);
	this->TextCopyItem->SetEnabled(bSelection);
	this->TextPasteItem->SetEnabled(Clipboard::HasText());
}

void NotepadForm::OnUndo(Component *pSender)
{
	this->Editor.Undo();
}

void NotepadForm::OnRedo(Component *pSender)
{
	this->Editor.Redo();
}

void NotepadForm::OnCut(Component *pSender)
{
	this->Editor.Cut();
}

void NotepadForm::OnCopy(Component *pSender)
{
	this->Editor.Copy();
	if(this->Editor.HasSelection())
	{
		this->SetStatus("Copied.");
	}
}

void NotepadForm::OnPaste(Component *pSender)
{
	this->Editor.Paste();
}

void NotepadForm::OnDelete(Component *pSender)
{
	this->Editor.Delete();
}

void NotepadForm::OnSelectAll(Component *pSender)
{
	this->Editor.SelectAll();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Search:

void NotepadForm::Find(bool bAsk)
{
	if(bAsk && !InputBox::Show(this, "Find", "Find what:", this->sFind, sizeof(this->sFind)))
	{
		return;
	}
	if(this->sFind[0] == '\0')
	{
		return;
	}
	bool bWrapped;
	if(!this->Editor.Find(this->sFind, &bWrapped))
	{
		char sText[NOTEPAD_MAX_FIND + 32];
		snprintf(sText, sizeof(sText), "\"%s\" was not found.", this->sFind);
		MessageBox::Show(this, sText, "Find", MB_OK, ICON_INFORMATION);
		return;
	}
	this->SetStatus(bWrapped ? "Found it after starting again at the top." : "");
}

void NotepadForm::OnFind(Component *pSender)
{
	this->Find(true);
}

void NotepadForm::OnFindNext(Component *pSender)
{
	this->Find(this->sFind[0] == '\0');
}

void NotepadForm::OnReplace(Component *pSender)
{
	if(!InputBox::Show(this, "Replace all", "Find what:", this->sFind, sizeof(this->sFind)) || this->sFind[0] == '\0'
		|| !InputBox::Show(this, "Replace all", "Replace it with:", this->sReplace, sizeof(this->sReplace)))
	{
		return;
	}
	const int iCount = this->Editor.ReplaceAll(this->sFind, this->sReplace);
	char sText[64];
	snprintf(sText, sizeof(sText), (iCount == 1) ? "Replaced %d time, Ctrl+Z undoes it." : "Replaced %d times, Ctrl+Z undoes it.",
		iCount);
	this->SetStatus(sText);
}

void NotepadForm::OnGoTo(Component *pSender)
{
	char sText[16];
	char sPrompt[48];
	snprintf(sText, sizeof(sText), "%d", this->Editor.CursorPosition().iLine + 1);
	snprintf(sPrompt, sizeof(sPrompt), "Line number, 1 to %d:", this->Editor.Document()->LineCount());
	if(InputBox::Show(this, "Go to line", sPrompt, sText, sizeof(sText)))
	{
		this->Editor.GoToLine(atoi(sText));
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//View and Help:

void NotepadForm::OnLineNumbers(Component *pSender)
{
	this->Editor.SetLineNumbers(!this->Editor.LineNumbers());
	this->LineNumbersItem->SetChecked(this->Editor.LineNumbers());
}

//The font of the last time. The one of the BIOS when there was none, or when it is not there anymore.
void NotepadForm::LoadFont(void)
{
	AppSettings Saved(TOS_APP_NAME);
	this->Editor.SetFont(Font::Get(Saved.GetText("font"), Saved.Get("font_size"), Saved.Get("font_bold") != 0));
}

void NotepadForm::OnFont(Component *pSender)
{
	FontDialog *pDialog = new FontDialog();
	pDialog->SetFixedWidthOnly(true);
	pDialog->SetSelectedFont(this->Editor.TextFont());
	if(pDialog->ShowDialog(this) == DIALOG_OK)
	{
		const Font *pFont = pDialog->SelectedFont();
		this->Editor.SetFont(pFont);
		AppSettings Saved(TOS_APP_NAME);
		Saved.SetText("font", pFont ? pFont->Name() : "");
		Saved.Set("font_size", pFont ? pFont->Size() : 0);
		Saved.Set("font_bold", (pFont && pFont->IsBold()) ? 1 : 0);
		if(!Saved.Save())
		{
			this->SetStatus("The font could not be saved for the next time.");
		}
	}
	delete pDialog;
}

void NotepadForm::OnKeys(Component *pSender)
{
	MessageBox::Show(this, sKeysText, "Keys", MB_OK, ICON_INFORMATION);
}

void NotepadForm::OnAbout(Component *pSender)
{
	char sVerBlurb[255];
	char sVerTitle[255];

	snprintf(sVerBlurb, sizeof(sVerBlurb), "%s v%s by %s\n\n%s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION);
	snprintf(sVerTitle, sizeof(sVerTitle), "About %s", TOS_APP_NAME);

	MessageBox::Show(this, sVerBlurb, sVerTitle, MB_OK, ICON_INFORMATION);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
