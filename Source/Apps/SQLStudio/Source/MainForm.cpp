///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SQLSTUDIO_MAINFORM_CPP_
#define _SQLSTUDIO_MAINFORM_CPP_
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    MainForm, see MainForm.h.
*/
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/sprintf.H"
#include "Common/Application/API.h"

#include "MainForm.h"
#include "ValueForm.h"
#include "TOSVersion.H"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MARGIN				6
#define BUTTON_HEIGHT		26
#define TOOLBAR_HEIGHT		(BUTTON_HEIGHT + 2 * MARGIN)
#define PAGER_HEIGHT		(BUTTON_HEIGHT + MARGIN)
#define PAGER_BUTTON_WIDTH	34
#define MIN_TREE_WIDTH		100
#define MIN_PAGE_WIDTH		260
#define MIN_EDITOR_HEIGHT	50
#define MIN_RESULT_HEIGHT	80
#define QUICK_JOB			50			//Milliseconds that the form waits for a job, before it displays that one is running.
#define MAX_SCRIPT_SIZE		(16 * 1024 * 1024)

#define TAB_BROWSE			0
#define TAB_QUERY			1

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The form.

MainForm::MainForm(void)
{
	this->bFilling = false;
	this->sSchema[0] = '\0';
	this->sTable[0] = '\0';
	this->iFirst = 0;
	this->iTotal = -1;
	this->iSort = -1;
	this->bSortDown = false;
	this->bBrowseLater = false;
	this->iScriptStart = 0;
	this->iTreeWidth = 210;
	this->iEditorHeight = 170;
	this->Editor.SetLineNumbers(true);
	this->Editor.SetLanguage("sql");
	this->PlaceControls();
	this->OnTab(this);
	this->UpdateState();
	this->FilesDropped.Add(this, &MainForm::OnFilesDropped);
}

MainForm::~MainForm(void)
{
	this->CloseDatabase();
}

//PlaceControls() gives it its place.
void MainForm::AddButton(Button *pButton, const char *sText, int iWidth, void (MainForm::*pMethod)(Component *))
{
	pButton->SetText(sText);
	pButton->SetSize(iWidth, BUTTON_HEIGHT);
	pButton->Click.Add(this, pMethod);
}

//A number between two others. The smaller one if there is no room.
static int Between(int iValue, int iMinimum, int iMaximum)
{
	iValue = (iValue > iMaximum) ? iMaximum : iValue;
	return (iValue < iMinimum) ? iMinimum : iValue;
}

void MainForm::PlaceControls(void)
{
	const Rect rContent = this->ContentRect();
	Button *pButtons[] = { &this->OpenButton, &this->SaveButton, &this->RollbackButton, &this->RunButton, &this->StopButton };
	int iX = MARGIN;
	for(uint uButton = 0; uButton < sizeof(pButtons) / sizeof(pButtons[0]); uButton++)
	{
		pButtons[uButton]->SetLocation(iX, rContent.iY + MARGIN);
		iX += pButtons[uButton]->Width() + ((uButton == 0 || uButton == 2) ? 3 * MARGIN : MARGIN); //In groups.
	}

	const int iTop = rContent.iY + TOOLBAR_HEIGHT;
	const int iHeight = rContent.Bottom() - iTop;
	const int iMaxTree = rContent.iWidth - MIN_PAGE_WIDTH - SPLITTER_SIZE;
	const int iTree = Between(this->iTreeWidth, MIN_TREE_WIDTH, iMaxTree);
	this->Tree.SetBounds(0, iTop, iTree, iHeight);
	this->Bar.SetLimits(MIN_TREE_WIDTH, iMaxTree);
	this->Bar.SetBounds(iTree, iTop, SPLITTER_SIZE, iHeight);

	const int iPage = iTree + SPLITTER_SIZE;
	const int iPageWidth = rContent.iWidth - iPage;
	const int iPageHeight = iHeight - TABSTRIP_HEIGHT;
	this->Tabs.SetBounds(iPage, iTop, iPageWidth, TABSTRIP_HEIGHT);
	this->BrowsePage.SetBounds(iPage, iTop + TABSTRIP_HEIGHT, iPageWidth, iPageHeight);
	this->QueryPage.SetBounds(iPage, iTop + TABSTRIP_HEIGHT, iPageWidth, iPageHeight);

	const int iPager = iPageHeight - PAGER_HEIGHT;
	this->Rows.SetBounds(0, 0, iPageWidth, iPager);
	Button *pPager[] = { &this->FirstButton, &this->PreviousButton, &this->NextButton, &this->LastButton };
	for(int iButton = 0; iButton < 4; iButton++)
	{
		pPager[iButton]->SetLocation(iButton * (PAGER_BUTTON_WIDTH + 2), iPager + MARGIN / 2);
	}
	const int iLabel = 4 * (PAGER_BUTTON_WIDTH + 2) + MARGIN;
	this->RowsLabel.SetBounds(iLabel, iPager + (PAGER_HEIGHT - Painter::LineHeight()) / 2, iPageWidth - iLabel, Painter::LineHeight());

	const int iMaxEditor = iPageHeight - SPLITTER_SIZE - TABSTRIP_HEIGHT - MIN_RESULT_HEIGHT;
	const int iEditor = Between(this->iEditorHeight, MIN_EDITOR_HEIGHT, iMaxEditor);
	const int iTabs = iEditor + SPLITTER_SIZE;
	const int iResult = iTabs + TABSTRIP_HEIGHT;
	this->Editor.SetBounds(0, 0, iPageWidth, iEditor);
	this->QueryBar.SetLimits(MIN_EDITOR_HEIGHT, iMaxEditor);
	this->QueryBar.SetBounds(0, iEditor, iPageWidth, SPLITTER_SIZE);
	this->ResultTabs.SetBounds(0, iTabs, iPageWidth, TABSTRIP_HEIGHT);
	this->Results.SetBounds(0, iResult, iPageWidth, iPageHeight - iResult);
	this->Messages.SetBounds(0, iResult, iPageWidth, iPageHeight - iResult);
}

void MainForm::OnResize(void)
{
	Form::OnResize();
	this->PlaceControls();
}

void MainForm::OnBar(Component *pSender)
{
	this->iTreeWidth = this->Bar.Position();
	this->PlaceControls();
}

void MainForm::OnQueryBar(Component *pSender)
{
	this->iEditorHeight = this->QueryBar.Position();
	this->PlaceControls();
}

void MainForm::OnTab(Component *pSender)
{
	const bool bBrowse = this->Tabs.SelectedIndex() == TAB_BROWSE;
	this->BrowsePage.SetVisible(bBrowse);
	this->QueryPage.SetVisible(!bBrowse);
	if(bBrowse && this->bBrowseLater)
	{
		this->Browse();
	}
	else if(!bBrowse && pSender != this)
	{
		this->Editor.Focus();
	}
	this->UpdateState();
}

void MainForm::UpdateState(void)
{
	const bool bBusy = this->Data.Busy();
	const bool bOpen = this->Data.IsOpen();
	const bool bIdle = bOpen && !bBusy;
	const bool bChanges = bIdle && this->Data.HasChanges(); //Can not be asked while a job runs.

	char sTitle[APPLICATION_MAX_PATH + 32];
	snprintf(sTitle, sizeof(sTitle), "%s%s%s", this->Data.Name(), bOpen ? " - " : "", TOS_APP_NAME);
	if(strcmp(sTitle, this->Text()) != 0)
	{
		this->SetText(sTitle);
	}
	if(!bBusy)
	{
		this->Status.SetPanelText(this->StatePanel, !bOpen ? "" : this->Data.IsReadOnly() ? "Read-only" : bChanges ? "Unsaved changes" : "Saved");
	}

	this->OpenButton.SetEnabled(!bBusy);
	this->SaveButton.SetEnabled(bChanges);
	this->RollbackButton.SetEnabled(bChanges);
	this->RunButton.SetEnabled(bIdle);
	this->StopButton.SetEnabled(bBusy);
	this->NewItem->SetEnabled(!bBusy);
	this->OpenItem->SetEnabled(!bBusy);
	this->SaveItem->SetEnabled(bChanges);
	this->RollbackItem->SetEnabled(bChanges);
	this->RefreshItem->SetEnabled(bIdle);
	this->RunItem->SetEnabled(bIdle);
	this->StopItem->SetEnabled(bBusy);

	const bool bPage = bIdle && this->Data.Page() && !this->bBrowseLater;
	const bool bAfter = bPage && this->iFirst + DATABASE_PAGE_ROWS < this->iTotal;
	this->FirstButton.SetEnabled(bPage && this->iFirst > 0);
	this->PreviousButton.SetEnabled(bPage && this->iFirst > 0);
	this->NextButton.SetEnabled(bAfter);
	this->LastButton.SetEnabled(bAfter);
}

void MainForm::ShowError(const char *sText)
{
	MessageBox::Show(this, sText, TOS_APP_NAME, MB_OK, ICON_ERROR);
}

void MainForm::OnExit(Component *pSender)
{
	this->Close();
}

void MainForm::OnAbout(Component *pSender)
{
	char sText[255];
	snprintf(sText, sizeof(sText), "%s v%s by %s\n\n%s\n\nSQLite %s", TOS_APP_NAME, TOS_APP_VERSION, TOS_APP_COMPANY, TOS_APP_DESCRIPTION,
		sqlite3_libversion());
	MessageBox::Show(this, sText, "About " TOS_APP_NAME, MB_OK, ICON_INFORMATION);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The database.

void MainForm::Start(const char *sPath)
{
	char sFull[APPLICATION_MAX_PATH];
	if(!sPath[0])
	{
		this->Status.SetText("Open a database, or make a new one, in the File menu.");
		return;
	}
	if(!FullPath(sPath, sFull))
	{
		this->ShowError("The path of the database is not valid.");
		return;
	}
	SYSFILEINFO Info;
	const bool bExists = FileSystem::GetFileInfo(sFull, &Info);
	if(!bExists)
	{
		char sText[APPLICATION_MAX_PATH + 48];
		snprintf(sText, sizeof(sText), "%s does not exist. Create it?", sFull);
		if(MessageBox::Show(this, sText, TOS_APP_NAME, MB_YESNO, ICON_QUESTION) != DIALOG_YES)
		{
			return;
		}
	}
	this->OpenDatabase(sFull, !bExists);
}

void MainForm::CloseDatabase(void)
{
	this->JobTimer.Stop();
	this->Rows.SetSource(NULL);
	this->Results.SetSource(NULL);
	this->bFilling = true;
	this->Tree.Clear();
	this->bFilling = false;
	this->ResultTabs.Clear();
	this->ResultTabs.Add("Messages");
	this->OnResultTab(this);
	this->Messages.LoadText("", 0);
	this->RowsLabel.SetText("");
	this->sTable[0] = '\0';
	this->bBrowseLater = false;
	this->Data.Close();
}

//The database that was open is closed, also if this fails.
bool MainForm::OpenDatabase(const char *sPath, bool bCreate)
{
	char sFull[APPLICATION_MAX_PATH];
	snprintf(sFull, sizeof(sFull), "%s", sPath);
	this->CloseDatabase();
	const bool bOk = this->Data.Open(sFull, bCreate);
	this->Status.SetText(bOk ? sFull : "");
	if(!bOk)
	{
		this->UpdateState();
		this->ShowError(this->Data.Error());
		return false;
	}
	this->Data.StartSchema();
	this->WaitForJob();
	return true;
}

bool MainForm::AskToStop(void)
{
	if(!this->Data.Busy())
	{
		return true;
	}
	if(MessageBox::Show(this, "The database is still working. Stop it?", TOS_APP_NAME, MB_YESNO, ICON_QUESTION) != DIALOG_YES)
	{
		return false;
	}
	this->bBrowseLater = false; //Otherwise that starts when the job is done.
	const DATABASEJOB eJob = this->Data.Job(); //It can be done by now, the timer still works while the question is displayed.
	this->Data.Stop();
	while(this->Data.Busy())
	{
		if(this->Data.Finished(1000))
		{
			this->JobDone(eJob);
		}
	}
	return true;
}

bool MainForm::SaveChanges(void)
{
	if(!this->Data.EndTransaction(true))
	{
		char sText[DATABASE_ERROR_SIZE + 80];
		snprintf(sText, sizeof(sText), "The changes could not be saved: %s.\n\nThey are still there, you can try again.", this->Data.Error());
		this->UpdateState();
		this->ShowError(sText);
		return false;
	}
	this->Status.SetText("The changes are saved.");
	this->UpdateState();
	return true;
}

bool MainForm::AskToSave(void)
{
	if(!this->Data.HasChanges())
	{
		return true;
	}
	char sText[APPLICATION_MAX_PATH + 32];
	snprintf(sText, sizeof(sText), "Save the changes to %s?", this->Data.Name());
	switch(MessageBox::Show(this, sText, TOS_APP_NAME, MB_YESNOCANCEL, ICON_QUESTION))
	{
		case DIALOG_YES:	return this->SaveChanges();
		case DIALOG_NO:		return true; //Closing the database rolls them back.
		default:			return false;
	}
}

bool MainForm::OnClosing(void)
{
	return this->AskToStop() && this->AskToSave();
}

void MainForm::OnNew(Component *pSender)
{
	if(!this->AskToSave())
	{
		return;
	}
	SaveFileDialog Dialog;
	Dialog.SetText("New database");
	Dialog.SetExtensions(".db;*");
	Dialog.SetDefaultExtension(".db");
	Dialog.SetFileName("New.db");
	if(Dialog.ShowDialog(this) != DIALOG_OK)
	{
		return;
	}
	//The dialog asked before replacing a file. That can be the one that is open.
	this->CloseDatabase();
	SYSFILEINFO Info;
	if(FileSystem::GetFileInfo(Dialog.FileName(), &Info) && !FileSystem::DeleteFile(Dialog.FileName()))
	{
		char sText[APPLICATION_MAX_PATH + 96];
		snprintf(sText, sizeof(sText), "%s could not be replaced: %s.", Dialog.FileName(), FileSystem::LastErrorText());
		this->Status.SetText("");
		this->UpdateState();
		this->ShowError(sText);
		return;
	}
	if(this->OpenDatabase(Dialog.FileName(), true))
	{
		this->Tabs.SetSelectedIndex(TAB_QUERY); //There is nothing to browse yet.
	}
}

//Files that were dropped on the form: the first one is opened.
void MainForm::OnFilesDropped(Component *pSender)
{
	char sPath[APPLICATION_MAX_PATH];
	strncpy(sPath, this->DragFiles()[0], APPLICATION_MAX_PATH - 1);
	sPath[APPLICATION_MAX_PATH - 1] = 0;
	const char *sEnd = sPath + strlen(sPath);
	if(strlen(sPath) > 4 && strcmpi(sEnd - 4, ".sql") == 0)
	{
		if(this->LoadScript(sPath))
		{
			this->Tabs.SetSelectedIndex(TAB_QUERY);
		}
	}
	else if(this->AskToSave())
	{
		this->OpenDatabase(sPath, false);
	}
}

void MainForm::OnOpen(Component *pSender)
{
	if(!this->AskToSave())
	{
		return;
	}
	OpenFileDialog Dialog;
	Dialog.SetText("Open database");
	Dialog.SetExtensions(".db;*");
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->OpenDatabase(Dialog.FileName(), false);
	}
}

void MainForm::OnSave(Component *pSender)
{
	this->SaveChanges();
}

void MainForm::OnRollback(Component *pSender)
{
	if(MessageBox::Show(this, "Undo all changes since they were saved the last time?", "Roll back", MB_YESNO, ICON_WARNING) != DIALOG_YES)
	{
		return;
	}
	if(!this->Data.EndTransaction(false))
	{
		this->ShowError(this->Data.Error());
	}
	else{
		this->Status.SetText("The changes are rolled back.");
	}
	this->OnRefresh(this);
}

void MainForm::OnRefresh(Component *pSender)
{
	this->iTotal = -1;
	this->bBrowseLater = this->sTable[0] != '\0';
	if(this->Data.StartSchema())
	{
		this->WaitForJob(); //And then the rows.
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Jobs.

void MainForm::WaitForJob(void)
{
	const DATABASEJOB eJob = this->Data.Job();
	if(eJob == JOB_NONE)
	{
		return;
	}
	if(this->Data.Finished(QUICK_JOB))
	{
		this->JobDone(eJob);
		return;
	}
	this->Status.SetPanelText(this->StatePanel, "Working...");
	this->UpdateState();
	this->JobTimer.Start();
}

void MainForm::OnTimer(Component *pSender)
{
	const DATABASEJOB eJob = this->Data.Job();
	if(this->Data.Finished(0))
	{
		this->JobDone(eJob);
	}
}

void MainForm::JobDone(DATABASEJOB eJob)
{
	this->JobTimer.Stop();
	if(this->Data.SchemaChanged())
	{
		this->FillTree();
	}
	if(eJob == JOB_SCRIPT)
	{
		this->ShowResults();
		if(this->Data.ChangedData())
		{
			this->iTotal = -1;
			this->bBrowseLater = this->sTable[0] != '\0';
		}
	}
	else if(eJob == JOB_BROWSE && !this->bBrowseLater)
	{
		this->ShowPage();
	}
	else if(eJob == JOB_SCHEMA && this->Data.Failed())
	{
		this->Status.SetText(this->Data.Error());
	}
	this->UpdateState();
	if(this->bBrowseLater)
	{
		this->Browse();
	}
}

void MainForm::OnStop(Component *pSender)
{
	this->Data.Stop();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The tables. The tag of a node is the row of its object in Objects() plus one.

TreeNode *MainForm::AddGroup(const char *sName, const char *sType)
{
	ResultSet *pObjects = this->Data.Objects();
	ResultSet *pColumns = this->Data.Columns();
	const bool bRows = strcmp(sType, "table") == 0 || strcmp(sType, "view") == 0;
	TreeNode *pGroup = this->Tree.Add(sName);
	int iCount = 0;
	int iColumn = 0; //They are in the same order as the objects.
	for(int iObject = 0; iObject < pObjects->RowCount(); iObject++)
	{
		if(strcmp(pObjects->CellText(iObject, OBJECT_TYPE), sType) != 0)
		{
			continue;
		}
		iCount++;
		char sText[TABLE_NAME_SIZE + 96];
		const char *sOwner = pObjects->CellText(iObject, OBJECT_TABLE);
		snprintf(sText, sizeof(sText), bRows ? "%s" : "%s (%s)", pObjects->CellText(iObject, OBJECT_NAME), sOwner);
		TreeNode *pNode = pGroup->Add(sText, (void *)(uintptr_t)(iObject + 1));
		for(; bRows && iColumn < pColumns->RowCount(); iColumn++)
		{
			const int iOwner = atoi(pColumns->CellText(iColumn, COLUMN_OBJECT));
			if(iOwner > iObject)
			{
				break;
			}
			if(iOwner == iObject)
			{
				const bool bKey = strcmp(pColumns->CellText(iColumn, COLUMN_KEY), "0") != 0;
				snprintf(sText, sizeof(sText), "%s  %s%s", pColumns->CellText(iColumn, COLUMN_NAME), pColumns->CellText(iColumn, COLUMN_TYPE),
					bKey ? "  key" : "");
				pNode->Add(sText);
			}
		}
	}
	char sText[64];
	snprintf(sText, sizeof(sText), "%s (%d)", sName, iCount);
	pGroup->SetText(sText);
	return pGroup;
}

void MainForm::FillTree(void)
{
	static const char *const sGroups[][2] = { { "Tables", "table" }, { "Views", "view" }, { "Indexes", "index" }, { "Triggers", "trigger" } };
	const int iGroups = sizeof(sGroups) / sizeof(sGroups[0]);
	bool bExpanded[iGroups] = { true, true, false, false };
	int iGroup = 0;
	for(TreeNode *pNode = this->Tree.FirstNode(); pNode && iGroup < iGroups; pNode = pNode->Next(), iGroup++)
	{
		bExpanded[iGroup] = pNode->Expanded() || (iGroup < 2 && !pNode->HasChildren());
	}

	this->bFilling = true;
	this->Tree.Clear();
	for(iGroup = 0; iGroup < iGroups; iGroup++)
	{
		TreeNode *pGroup = this->AddGroup(sGroups[iGroup][0], sGroups[iGroup][1]);
		if(bExpanded[iGroup])
		{
			pGroup->Expand();
		}
	}

	//The table that was selected before.
	const int iObject = this->FindTable();
	for(TreeNode *pGroup = this->Tree.FirstNode(); pGroup && iObject >= 0; pGroup = pGroup->Next())
	{
		for(TreeNode *pNode = pGroup->FirstChild(); pNode; pNode = pNode->Next())
		{
			if(pNode->Tag() == (void *)(uintptr_t)(iObject + 1))
			{
				this->Tree.SetSelectedNode(pNode);
			}
		}
	}
	this->bFilling = false;

	if(this->sTable[0] && iObject < 0)
	{
		this->sTable[0] = '\0';
		this->bBrowseLater = false;
		this->Rows.SetSource(NULL);
		this->RowsLabel.SetText("");
	}
}

int MainForm::FindTable(void)
{
	ResultSet *pObjects = this->Data.Objects();
	for(int iObject = 0; this->sTable[0] && pObjects && iObject < pObjects->RowCount(); iObject++)
	{
		const char *sType = pObjects->CellText(iObject, OBJECT_TYPE);
		if((strcmp(sType, "table") == 0 || strcmp(sType, "view") == 0) && strcmp(pObjects->CellText(iObject, OBJECT_NAME), this->sTable) == 0
			&& strcmp(pObjects->CellText(iObject, OBJECT_SCHEMA), this->sSchema) == 0)
		{
			return iObject;
		}
	}
	return -1;
}

int MainForm::SelectedObject(void)
{
	TreeNode *pNode = this->Tree.SelectedNode();
	return pNode ? (int)(uintptr_t)pNode->Tag() - 1 : -1;
}

void MainForm::OnTreeSelect(Component *pSender)
{
	const int iObject = this->bFilling ? -1 : this->SelectedObject();
	if(iObject < 0 || (this->Data.Busy() && this->Data.Job() != JOB_BROWSE))
	{
		return; //A script can make a new list of tables at any moment.
	}
	ResultSet *pObjects = this->Data.Objects();
	const char *sType = pObjects->CellText(iObject, OBJECT_TYPE);
	const char *sName = pObjects->CellText(iObject, OBJECT_NAME);
	if((strcmp(sType, "table") != 0 && strcmp(sType, "view") != 0) || strlen(sName) >= sizeof(this->sTable)
		|| (this->FindTable() == iObject && !this->bBrowseLater))
	{
		return;
	}
	strcpy(this->sTable, sName);
	snprintf(this->sSchema, sizeof(this->sSchema), "%s", pObjects->CellText(iObject, OBJECT_SCHEMA));
	this->iFirst = 0;
	this->iTotal = -1;
	this->iSort = -1;
	this->Browse();
}

void MainForm::OnTreeActivated(Component *pSender)
{
	this->OnBrowseObject(pSender);
}

void MainForm::OnTreeMenu(Component *pSender)
{
	const int iObject = this->Data.Busy() ? -1 : this->SelectedObject();
	const char *sType = (iObject >= 0) ? this->Data.Objects()->CellText(iObject, OBJECT_TYPE) : "";
	const bool bRows = strcmp(sType, "table") == 0 || strcmp(sType, "view") == 0;
	this->BrowseObjectItem->SetEnabled(bRows);
	this->SelectStatementItem->SetEnabled(bRows);
	this->ShowStatementItem->SetEnabled(iObject >= 0);
}

void MainForm::OnBrowseObject(Component *pSender)
{
	if(this->SelectedObject() >= 0 && this->SelectedObject() == this->FindTable())
	{
		this->Tabs.SetSelectedIndex(TAB_BROWSE);
	}
}

void MainForm::OnSelectStatement(Component *pSender)
{
	const int iObject = this->SelectedObject();
	if(iObject < 0 || this->Data.Busy())
	{
		return;
	}
	const char *sSchema = this->Data.Objects()->CellText(iObject, OBJECT_SCHEMA);
	char *sText = sqlite3_mprintf("%sSELECT * FROM %s\"%w\" LIMIT 100;", (this->Editor.CursorColumn() > 0) ? "\n" : "",
		(strcmp(sSchema, "temp") == 0) ? "temp." : "", this->Data.Objects()->CellText(iObject, OBJECT_NAME));
	this->Tabs.SetSelectedIndex(TAB_QUERY);
	if(sText)
	{
		this->Editor.InsertText(sText);
	}
	sqlite3_free(sText);
	this->Editor.Focus();
}

void MainForm::OnShowStatement(Component *pSender)
{
	const int iObject = this->SelectedObject();
	if(iObject >= 0 && !this->Data.Busy())
	{
		ResultSet *pObjects = this->Data.Objects();
		ValueForm::Show(this, pObjects->CellText(iObject, OBJECT_NAME), pObjects->CellText(iObject, OBJECT_SQL), "sql");
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The rows of a table.

void MainForm::Browse(void)
{
	this->bBrowseLater = this->sTable[0] != '\0';
	if(!this->bBrowseLater || this->Tabs.SelectedIndex() != TAB_BROWSE)
	{
		return;
	}
	if(this->Data.Busy())
	{
		if(this->Data.Job() == JOB_BROWSE)
		{
			this->Data.Stop(); //Nobody waits for the other table any more. JobDone() starts this one.
		}
		return;
	}
	this->bBrowseLater = false;
	this->Rows.SetSource(NULL); //The page goes away.
	this->RowsLabel.SetText("Reading...");
	if(this->Data.StartBrowse(this->sSchema, this->sTable, this->iFirst, this->iSort, this->bSortDown, this->iTotal))
	{
		this->WaitForJob();
	}
	else{
		this->RowsLabel.SetForeColor(COLOR_ERROR);
		this->RowsLabel.SetText(this->Data.Error());
		this->UpdateState();
	}
}

void MainForm::ShowPage(void)
{
	char sText[DATABASE_ERROR_SIZE];
	if(this->Data.Failed())
	{
		this->RowsLabel.SetForeColor(COLOR_ERROR);
		this->RowsLabel.SetText(this->Data.Error());
		return;
	}
	ResultSet *pPage = this->Data.Page();
	this->iFirst = this->Data.PageFirst();
	this->iTotal = this->Data.PageTotal();
	this->Rows.SetSource(pPage);
	this->Rows.SetFirstNumber((int)this->iFirst + 1);
	this->Rows.SetSort(this->iSort, this->bSortDown);
	if(this->iTotal == 0)
	{
		sqlite3_snprintf(sizeof(sText), sText, "No rows");
	}
	else{
		sqlite3_snprintf(sizeof(sText), sText, "%,lld - %,lld of %,lld row%s", this->iFirst + 1, this->iFirst + pPage->RowCount(), this->iTotal,
			(this->iTotal == 1) ? "" : "s");
	}
	this->RowsLabel.SetForeColor(COLOR_TEXT);
	this->RowsLabel.SetText(sText);
}

void MainForm::GoToPage(sqlite3_int64 iFirst)
{
	this->iFirst = (iFirst < 0) ? 0 : iFirst;
	this->Browse();
}

void MainForm::OnFirst(Component *pSender)
{
	this->GoToPage(0);
}

void MainForm::OnPrevious(Component *pSender)
{
	this->GoToPage(this->iFirst - DATABASE_PAGE_ROWS);
}

void MainForm::OnNext(Component *pSender)
{
	this->GoToPage(this->iFirst + DATABASE_PAGE_ROWS);
}

void MainForm::OnLast(Component *pSender)
{
	this->GoToPage((this->iTotal - 1) / DATABASE_PAGE_ROWS * DATABASE_PAGE_ROWS);
}

void MainForm::OnSort(Component *pSender)
{
	this->iSort = this->Rows.SortColumn();
	this->bSortDown = this->Rows.SortDown();
	this->GoToPage(0);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Statements.

void MainForm::OnRun(Component *pSender)
{
	if(this->Tabs.SelectedIndex() != TAB_QUERY)
	{
		this->Tabs.SetSelectedIndex(TAB_QUERY); //To see what will be executed, before it is.
		return;
	}
	if(!this->Data.IsOpen() || this->Data.Busy())
	{
		return;
	}
	const bool bSelection = this->Editor.HasSelection();
	const long iStart = bSelection ? this->Editor.Send(SCI_GETSELECTIONSTART) : 0;
	char *sSql = bSelection ? this->Editor.SelectedText() : this->Editor.Text();
	this->iScriptStart = this->Editor.Send(SCI_SELECTIONISRECTANGLE) ? -1 : iStart;
	if(!sSql)
	{
		this->ShowError("There is not enough memory.");
		return;
	}
	this->Results.SetSource(NULL); //The results go away.
	this->ResultTabs.Clear();
	this->ResultTabs.Add("Messages");
	this->OnResultTab(this);
	this->Messages.LoadText("", 0);
	this->Status.SetText("");
	if(this->Data.StartScript(sSql, (int)this->Editor.Send(SCI_LINEFROMPOSITION, iStart) + 1))
	{
		this->WaitForJob();
	}
	else{
		this->ShowError(this->Data.Error());
	}
}

void MainForm::ShowResults(void)
{
	const int iCount = this->Data.ResultCount();
	this->ResultTabs.Clear();
	for(int iResult = 0; iResult < iCount; iResult++)
	{
		char sText[24];
		snprintf(sText, sizeof(sText), (iCount == 1) ? "Result" : "Result %d", iResult + 1);
		this->ResultTabs.Add(sText);
	}
	this->ResultTabs.Add("Messages");
	const char *sMessages = this->Data.Messages();
	this->Messages.LoadText(sMessages, strlen(sMessages));
	const bool bFailed = this->Data.Failed();
	this->ResultTabs.SetSelectedIndex((bFailed || iCount == 0) ? iCount : iCount - 1);
	this->OnResultTab(this);
	if(bFailed)
	{
		this->Status.SetText(this->Data.Error());
		this->ShowErrorPlace();
	}
	else{
		//The last message, without its line break.
		char sLast[160];
		int iEnd = strlen(sMessages);
		iEnd -= (iEnd > 0) ? 1 : 0;
		int iStart = iEnd;
		while(iStart > 0 && sMessages[iStart - 1] != '\n')
		{
			iStart--;
		}
		sqlite3_snprintf(sizeof(sLast), sLast, "%.*s", iEnd - iStart, sMessages + iStart);
		this->Status.SetText(sLast);
	}
}

//Puts the cursor of the editor where the error is.
void MainForm::ShowErrorPlace(void)
{
	const int iOffset = this->Data.ErrorOffset();
	if(iOffset < 0 || this->iScriptStart < 0)
	{
		return;
	}
	const long iPlace = this->iScriptStart + iOffset;	//After the end is the end: the text can be another one by now.
	this->Editor.Select(iPlace, iPlace);				//Nothing is selected, so F5 still executes everything.
	this->Editor.Focus();
}

void MainForm::OnResultTab(Component *pSender)
{
	const int iResult = this->ResultTabs.SelectedIndex();
	const bool bGrid = iResult < this->ResultTabs.Count() - 1; //The last one has the messages.
	this->Results.SetVisible(bGrid);
	this->Messages.SetVisible(!bGrid);
	if(bGrid && this->Results.Source() != this->Data.Result(iResult))
	{
		this->Results.SetSource(this->Data.Result(iResult));
	}
}

bool MainForm::LoadScript(const char *sPath)
{
	char sWhy[TEXTFILE_WHY_SIZE];
	if(!this->Editor.LoadFile(sPath, MAX_SCRIPT_SIZE, sWhy))
	{
		this->ShowError(sWhy);
		return false;
	}
	return true;
}

bool MainForm::SaveScript(const char *sPath)
{
	char sWhy[TEXTFILE_WHY_SIZE];
	if(!this->Editor.SaveFile(sPath, sWhy))
	{
		this->ShowError(sWhy);
		return false;
	}
	return true;
}

void MainForm::OnOpenScript(Component *pSender)
{
	if(this->Editor.IsModified() && MessageBox::Show(this, "Replace the statements in the editor? They are not saved to a file.", TOS_APP_NAME,
		MB_YESNO, ICON_QUESTION) != DIALOG_YES)
	{
		return;
	}
	OpenFileDialog Dialog;
	Dialog.SetText("Load statements");
	Dialog.SetExtensions(".sql;*");
	if(Dialog.ShowDialog(this) == DIALOG_OK && this->LoadScript(Dialog.FileName()))
	{
		this->Tabs.SetSelectedIndex(TAB_QUERY);
	}
}

void MainForm::OnSaveScript(Component *pSender)
{
	SaveFileDialog Dialog;
	Dialog.SetText("Save statements");
	Dialog.SetExtensions(".sql;*");
	Dialog.SetDefaultExtension(".sql");
	Dialog.SetFileName("Query.sql");
	if(Dialog.ShowDialog(this) == DIALOG_OK)
	{
		this->SaveScript(Dialog.FileName());
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The menu of both grids.

DataGrid *MainForm::ActiveGrid(void)
{
	return (this->Tabs.SelectedIndex() == TAB_BROWSE) ? &this->Rows : &this->Results;
}

void MainForm::OnGridMenu(Component *pSender)
{
	const bool bCell = this->ActiveGrid()->SelectedRow() >= 0;
	this->ShowValueItem->SetEnabled(bCell);
	this->CopyValueItem->SetEnabled(bCell);
	this->CopyRowItem->SetEnabled(bCell);
}

void MainForm::OnShowValue(Component *pSender)
{
	DataGrid *pGrid = this->ActiveGrid();
	if(pGrid->SelectedRow() >= 0)
	{
		ValueForm::Show(this, pGrid->Source()->ColumnName(pGrid->SelectedColumn()),
			pGrid->Source()->CellText(pGrid->SelectedRow(), pGrid->SelectedColumn()));
	}
}

void MainForm::OnCopyValue(Component *pSender)
{
	this->ActiveGrid()->CopyCell();
}

void MainForm::OnCopyRow(Component *pSender)
{
	this->ActiveGrid()->CopyRow();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
