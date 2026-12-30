////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FILEDIALOG_CPP_
#define _FORMS_FILEDIALOG_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    OpenFileDialog and SaveFileDialog, see FileDialog.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "RecentItems.h"
#include "../String.H"
#include "../sprintf.H"
#include "FileDialog.h"
#include "MessageBox.h"
#include "../Trash/Trash.h"
#include "FileIcons.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TAG_DIRECTORY	((void *)1)
#define TAG_FILE		((void *)2)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Directory and name: "C:\" and "A" is "C:\A", "C:\B" and "A" is "C:\B\A".
static void JoinPath(char *sOut, const char *sDirectory, const char *sName)
{
	const uint uLength = strlen(sDirectory);
	snprintf(sOut, APPLICATION_MAX_PATH, (uLength && sDirectory[uLength - 1] == '\\') ? "%s%s" : "%s\\%s", sDirectory, sName);
}

//"C:\A\B" is "C:\A", "C:\A" is "C:\", "C:\" stays.
static void ParentOf(char *sPath)
{
	int iLast = -1;
	int iFirst = -1;
	for(int iChar = 0; sPath[iChar]; iChar++)
	{
		if(sPath[iChar] == '\\')
		{
			iLast = iChar;
			iFirst = (iFirst < 0) ? iChar : iFirst;
		}
	}
	if(iLast < 0)
	{
		return;
	}
	sPath[(iLast == iFirst) ? iLast + 1 : iLast] = 0;
}

static bool IsDirectory(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
}

static bool EndsWith(const char *sName, const char *sEnd)
{
	const uint uName = strlen(sName);
	const uint uEnd = strlen(sEnd);
	return uName >= uEnd && strcmpi(sName + uName - uEnd, sEnd) == 0;
}

//Has the name of this path an extension? A "." at the start of a name is none.
static bool HasExtension(const char *sPath)
{
	const char *sName = sPath;
	for(const char *pChar = sPath; *pChar; pChar++)
	{
		sName = (*pChar == '\\' || *pChar == ':') ? pChar + 1 : sName;
	}
	for(const char *pChar = sName + (*sName ? 1 : 0); *pChar; pChar++)
	{
		if(*pChar == '.')
		{
			return true;
		}
	}
	return false;
}

//In one of them, with ";" between them.
static bool EndsWithOne(const char *sText, const char *sEnds)
{
	char sEnd[FILE_MAX_NAME];
	uint uLength = 0;
	for(;; sEnds++)
	{
		if(*sEnds && *sEnds != ';')
		{
			sEnd[uLength] = *sEnds;
			uLength += (uLength + 1 < sizeof(sEnd)) ? 1 : 0;
			continue;
		}
		sEnd[uLength] = '\0';
		if(EndsWith(sText, sEnd))
		{
			return true;
		}
		if(!*sEnds)
		{
			return false;
		}
		uLength = 0;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileDialog::FileDialog(bool bSave, bool bDirectories)
{
	this->bSave = bSave;
	this->bDirectories = bDirectories;
	this->bLoading = false;
	this->bLoaded = false;
	this->sExtensions[0] = 0;
	this->sDefault[0] = 0;
	this->iFilters = 0;
	this->sDirectory[0] = 0;
	this->sResult[0] = 0;
	this->pMany = NULL;
	this->iMany = 0;
	this->sMarked[0] = 0;
	this->SetText(bSave ? "Save as" : "Open");
	this->Name.SetMaxLength(FILE_MAX_NAME - 1);

	this->Ok.SetText(bSave ? "&Save" : "&Open");
	if(bDirectories)
	{
		this->SetText("Choose a directory");
		this->Ok.SetText("&Select");
		this->NameLabel.SetText("Directory:");
		this->TypeLabel.SetVisible(false);
		this->Types.SetVisible(false);
	}

	this->Menu.Add("New &directory...", this, &FileDialog::OnNewDirectory);
	this->pDelete = this->Menu.Add("&Delete", this, &FileDialog::OnDelete);
	this->pDelete->SetShortcut(KEY_DELETE, 0);
	this->Menu.Opening.Add(this, &FileDialog::OnMenuOpening);
	this->Files.SetContextMenu(&this->Menu);

	this->Path.SetShowHidden(true);	//The list has them too.
}

FileDialog::~FileDialog(void)
{
	free(this->pMany);
}

void FileDialog::ForgetMany(void)
{
	free(this->pMany);
	this->pMany = NULL;
	this->iMany = 0;
}

int FileDialog::FileCount(void)
{
	return this->pMany ? this->iMany : (this->sResult[0] ? 1 : 0);
}

const char *FileDialog::FileName(int iFile)
{
	if(iFile < 0 || iFile >= this->FileCount())
	{
		return "";
	}
	return this->pMany ? this->pMany + iFile * APPLICATION_MAX_PATH : this->sResult;
}

void FileDialog::SetExtensions(const char *sExtensions)
{
	strncpy(this->sExtensions, sExtensions ? sExtensions : "", sizeof(this->sExtensions) - 1);
	this->sExtensions[sizeof(this->sExtensions) - 1] = 0;
}

void FileDialog::SetDefaultExtension(const char *sExtension)
{
	strncpy(this->sDefault, sExtension ? sExtension : "", sizeof(this->sDefault) - 1);
	this->sDefault[sizeof(this->sDefault) - 1] = 0;
}

void FileDialog::SetDirectory(const char *sDirectory)
{
	char sFull[APPLICATION_MAX_PATH];
	if(sDirectory && FullPath(sDirectory, sFull) && IsDirectory(sFull))
	{
		strcpy(this->sDirectory, sFull);
	}
}

void FileDialog::SetFileName(const char *sName)
{
	//Only the name: a path also sets the directory.
	const char *sOnlyName = sName ? sName : "";
	for(const char *pChar = sOnlyName; *pChar; pChar++)
	{
		if(*pChar == '\\')
		{
			sOnlyName = pChar + 1;
		}
	}
	if(sOnlyName != sName && sName)
	{
		char sDirectory[APPLICATION_MAX_PATH];
		strncpy(sDirectory, sName, sOnlyName - sName);
		sDirectory[sOnlyName - sName] = 0;
		this->SetDirectory(sDirectory);
	}
	this->Name.SetText(sOnlyName);
}

void FileDialog::OnShown(Component *pSender)
{
	//Each time it is displayed: the disks may have changed.
	if(!this->bLoaded)
	{
		this->bLoaded = true;
		this->ForgetMany();
		this->sResult[0] = 0;
		if(!this->sDirectory[0])
		{
			strncpy(this->sDirectory, GetCurrentDirectory(), APPLICATION_MAX_PATH - 1);
			this->sDirectory[APPLICATION_MAX_PATH - 1] = 0;
		}
		this->LoadDisks();
		this->LoadTypes();
		char sDesktop[APPLICATION_MAX_PATH];
		AppSettings::GetPath("Explore", "Contents", sDesktop);
		this->DesktopButton.SetEnabled(IsDirectory(sDesktop));
		this->Load(this->sDirectory);
		this->Name.Focus();
		this->Name.SelectAll();
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileDialog::LoadDisks(void)
{
	SYSDISKINFO Disks[FILEDIALOG_MAX_DISKS];
	uint uCount = FileSystem::ListDisks(Disks, FILEDIALOG_MAX_DISKS);
	uCount = (uCount > FILEDIALOG_MAX_DISKS) ? FILEDIALOG_MAX_DISKS : uCount;
	this->bLoading = true;
	this->Disks.Clear();
	for(uint uDisk = 0; uDisk < uCount; uDisk++)
	{
		const char sName[3] = { Disks[uDisk].cLetter, ':', 0 };
		this->cDisks[uDisk] = Disks[uDisk].cLetter;
		this->Disks.Add(sName, NULL, (Disks[uDisk].uType == DISKTYPE_CD) ? ICON_CD : ICON_DISK);
	}
	this->bLoading = false;
}

void FileDialog::AddType(const char *sText, const char *sFilter)
{
	if(this->iFilters < FILEDIALOG_MAX_TYPES)
	{
		strncpy(this->sFilters[this->iFilters], sFilter, FILEDIALOG_TYPE_SIZE - 1);
		this->sFilters[this->iFilters][FILEDIALOG_TYPE_SIZE - 1] = 0;
		this->iFilters++;
		this->Types.Add(sText);
	}
}

void FileDialog::LoadTypes(void)
{
	//The extensions one by one, and whether there is a "*".
	char sOne[FILEDIALOG_MAX_TYPES][32];
	int iOnes = 0;
	uint uLength = 0;
	bool bAll = false;
	for(const char *pChar = this->sExtensions;; pChar++)
	{
		if(*pChar && *pChar != ';')
		{
			if(iOnes < FILEDIALOG_MAX_TYPES && uLength + 1 < sizeof(sOne[0]))
			{
				sOne[iOnes][uLength++] = *pChar;
			}
			continue;
		}
		if(uLength)
		{
			sOne[iOnes][uLength] = 0;
			if(strcmpi(sOne[iOnes], "*") == 0)
			{
				bAll = true;
			}
			else{
				iOnes++;
			}
			uLength = 0;
		}
		if(!*pChar)
		{
			break;
		}
	}

	this->bLoading = true;
	this->Types.Clear();
	this->iFilters = 0;
	char sText[FILEDIALOG_TYPE_SIZE * 2];
	if(iOnes > 1)
	{
		char sEvery[FILEDIALOG_TYPE_SIZE];
		sEvery[0] = 0;
		uint uText = snprintf(sText, sizeof(sText), "All of these (");
		uint uEvery = 0;
		for(int iOne = 0; iOne < iOnes; iOne++)
		{
			if(uEvery + strlen(sOne[iOne]) + 2 < sizeof(sEvery))
			{
				uEvery += snprintf(sEvery + uEvery, sizeof(sEvery) - uEvery, iOne ? ";%s" : "%s", sOne[iOne]);
				uText += snprintf(sText + uText, sizeof(sText) - uText, iOne ? ", %s" : "%s", sOne[iOne]);
			}
		}
		snprintf(sText + uText, sizeof(sText) - uText, ")");
		this->AddType(sText, sEvery);
	}
	int iDefault = 0;
	for(int iOne = 0; iOne < iOnes; iOne++)
	{
		//To save, the line of the default extension is chosen at first.
		if(this->bSave && strcmpi(sOne[iOne], this->sDefault) == 0)
		{
			iDefault = this->iFilters;
		}
		snprintf(sText, sizeof(sText), "%s files", sOne[iOne]);
		this->AddType(sText, sOne[iOne]);
	}
	if(bAll || !iOnes)
	{
		this->AddType("All files", "");
	}
	this->Types.SetSelectedIndex(iDefault);
	this->bLoading = false;
}

const char *FileDialog::Filter(void)
{
	const int iType = this->Types.SelectedIndex();
	return (iType >= 0 && iType < this->iFilters) ? this->sFilters[iType] : "";
}

const char *FileDialog::AddedExtension(void)
{
	const char *sFilter = this->Filter();
	for(const char *pChar = sFilter; *pChar; pChar++)
	{
		if(*pChar == ';')
		{
			return this->sDefault;
		}
	}
	return sFilter[0] ? sFilter : this->sDefault;
}

void FileDialog::Load(const char *sDirectory)
{
	char sNew[APPLICATION_MAX_PATH];
	strncpy(sNew, sDirectory, APPLICATION_MAX_PATH - 1);
	sNew[APPLICATION_MAX_PATH - 1] = 0;

	this->bLoading = true;
	this->Files.Clear();
	int iDirectories = 0;
	uint uPosition = 0;
	SYSFILEINFO Batch[16];
	uint uCount;
	while((uCount = FileSystem::ReadDirectory(sNew, &uPosition, Batch, 16)) > 0)
	{
		for(uint uItem = 0; uItem < uCount; uItem++)
		{
			const SYSFILEINFO *pInfo = &Batch[uItem];
			const bool bDirectory = (pInfo->uAttributes & FILEATTRIB_DIRECTORY) != 0;
			if(!bDirectory && (this->bDirectories || (this->Filter()[0] && !EndsWithOne(pInfo->sName, this->Filter()))))
			{
				continue;
			}
			//In order of the name, the directories first.
			int iAt = bDirectory ? 0 : iDirectories;
			const int iEnd = bDirectory ? iDirectories : this->Files.Count();
			while(iAt < iEnd && strcmpi(this->Files.ItemText(iAt), pInfo->sName) < 0)
			{
				iAt++;
			}
			const uint uIcon = bDirectory ? ICON_DIRECTORY : EndsWith(pInfo->sName, APPLICATION_EXTENSION) ? ICON_APPLICATION : ICON_FILE;
			iAt = this->Files.Insert(iAt, pInfo->sName, bDirectory ? TAG_DIRECTORY : TAG_FILE, uIcon);
			if(!bDirectory && iAt >= 0)
			{
				char sPath[APPLICATION_MAX_PATH];
				JoinPath(sPath, sNew, pInfo->sName);
				this->Files.SetItemImage(iAt, FileIcons::Get(sPath, ICON_SIZE));
			}
			if(bDirectory)
			{
				iDirectories++;
			}
			else if(iAt >= 0)
			{
				char sSize[24];
				FileSizeText(sSize, sizeof(sSize), pInfo->uSize);
				this->Files.SetItemDetail(iAt, sSize);
			}
		}
	}
	strcpy(this->sDirectory, sNew);
	this->Path.SetPath(sNew);
	if(this->bDirectories)
	{
		this->Name.SetText("");
	}
	for(int iDisk = 0; iDisk < this->Disks.Count(); iDisk++)
	{
		if(this->cDisks[iDisk] == sNew[0] || this->cDisks[iDisk] == sNew[0] - 'a' + 'A')
		{
			this->Disks.SetSelectedIndex(iDisk);
		}
	}
	this->bLoading = false;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void FileDialog::OnDisk(Component *pSender)
{
	const int iDisk = this->Disks.SelectedIndex();
	if(this->bLoading || iDisk < 0)
	{
		return;
	}
	const char sRoot[4] = { this->cDisks[iDisk], ':', '\\', 0 };
	this->Load(sRoot);
}

void FileDialog::OnUp(Component *pSender)
{
	char sParent[APPLICATION_MAX_PATH];
	strcpy(sParent, this->sDirectory);
	ParentOf(sParent);
	this->Load(sParent);
}

//A directory is displayed. Of a file, its directory, with the name in "File name". The path can be in quotes, and it can start in
//	the directory that is displayed.
void FileDialog::OnPathChosen(Component *pSender)
{
	char sTyped[APPLICATION_MAX_PATH];
	const char *sTarget = this->Path.Target();
	sTarget += (*sTarget == '"') ? 1 : 0;
	snprintf(sTyped, sizeof(sTyped), "%s", sTarget);
	uint uLength = strlen(sTyped);
	while(uLength && (sTyped[uLength - 1] == '"' || sTyped[uLength - 1] == ' '))
	{
		sTyped[--uLength] = '\0';
	}
	if(!uLength)
	{
		this->Path.EndEdit();
		this->Files.Focus();
		return;
	}
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		sTyped[uChar] = (sTyped[uChar] == '/') ? '\\' : sTyped[uChar];
	}
	char sJoined[APPLICATION_MAX_PATH];
	if(sTyped[0] == '\\')
	{
		snprintf(sJoined, sizeof(sJoined), "%c:%s", this->sDirectory[0], sTyped);
	}
	else if(sTyped[1] == ':')
	{
		snprintf(sJoined, sizeof(sJoined), (uLength == 2) ? "%s\\" : "%s", sTyped);
	}
	else{
		JoinPath(sJoined, this->sDirectory, sTyped);
	}
	char sPath[APPLICATION_MAX_PATH];
	SYSFILEINFO Info;
	const bool bFull = FullPath(sJoined, sPath);
	if(bFull)
	{
		FileSystem::RealCase(sPath);
	}
	if(bFull && IsDirectory(sPath))
	{
		this->Path.EndEdit();
		this->Load(sPath);
		this->Files.Focus();
		return;
	}
	if(bFull && !this->bDirectories && FileSystem::GetFileInfo(sPath, &Info))
	{
		char sParent[APPLICATION_MAX_PATH];
		strcpy(sParent, sPath);
		ParentOf(sParent);
		this->Path.EndEdit();
		this->Load(sParent);
		this->SetFileName(sPath + LastIndexOf(sPath, '\\') + 1);
		this->Name.Focus();
		return;
	}
	//What was typed stays, to correct it.
	char sMessage[APPLICATION_MAX_PATH + 48];
	snprintf(sMessage, sizeof(sMessage), "There is no directory %s.", sTyped);
	MessageBox::Show(this, sMessage, this->Text(), MB_OK, ICON_ERROR);
}

void FileDialog::OnPathCancelled(Component *pSender)
{
	this->Files.Focus();
}

void FileDialog::OnDesktop(Component *pSender)
{
	char sDesktop[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Explore", "Contents", sDesktop);
	this->Load(sDesktop);
}

void FileDialog::OnType(Component *pSender)
{
	if(this->bLoading || !this->bLoaded)
	{
		return;
	}
	//To save, the name gets the extension of what was chosen.
	const char *sFilter = this->Filter();
	const char *sName = this->Name.Text();
	if(this->bSave && sFilter[0] && HasExtension(sName) && !EndsWithOne(sName, sFilter))
	{
		char sNew[FILE_MAX_NAME];
		int iDot = 0;
		for(int iChar = 1; sName[iChar]; iChar++)
		{
			iDot = (sName[iChar] == '.') ? iChar : iDot;
		}
		if(iDot && EndsWithOne(sName, this->sExtensions) && this->AddedExtension()[0])
		{
			snprintf(sNew, sizeof(sNew), "%.*s%s", iDot, sName, this->AddedExtension());
			this->Name.SetText(sNew);
		}
	}
	this->Load(this->sDirectory);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Making and deleting:

bool FileDialog::Selected(char *sPath)
{
	const int iItem = this->Files.SelectedIndex();
	if(iItem < 0)
	{
		return false;
	}
	JoinPath(sPath, this->sDirectory, this->Files.ItemText(iItem));
	return true;
}

void FileDialog::OnMenuOpening(Component *pSender)
{
	char sPath[APPLICATION_MAX_PATH];
	this->pDelete->SetEnabled(this->Selected(sPath) && !TrashBin::IsTrash(sPath));
}

void FileDialog::OnNewDirectory(Component *pSender)
{
	char sName[FILE_MAX_NAME] = "New directory";
	if(!InputBox::Show(this, "New directory", "The name of the directory:", sName, sizeof(sName)) || !sName[0])
	{
		return;
	}
	bool bPath = false;
	for(const char *pChar = sName; *pChar; pChar++)
	{
		bPath = bPath || *pChar == ':' || *pChar == '\\';
	}
	char sPath[APPLICATION_MAX_PATH];
	JoinPath(sPath, this->sDirectory, sName);
	if(bPath || !FileSystem::CreateDirectory(sPath))
	{
		char sMessage[APPLICATION_MAX_PATH + 96];
		snprintf(sMessage, sizeof(sMessage), "%s could not be made: %s", sName, bPath ? "a name can not have \"\\\" or \":\"." : FileSystem::LastErrorText());
		MessageBox::Show(this, sMessage, this->Text(), MB_OK, ICON_ERROR);
		return;
	}
	this->Load(this->sDirectory);
	this->Files.SetSelectedIndex(this->Files.IndexOf(sName));
	this->Files.EnsureVisible(this->Files.SelectedIndex());
}

//Like in Explore: to the Trash Bin without a question, that can be undone. There is one before deleting for good.
void FileDialog::OnDelete(Component *pSender)
{
	char sPath[APPLICATION_MAX_PATH];
	if(!this->Selected(sPath) || TrashBin::IsTrash(sPath))
	{
		return;
	}
	const bool bDirectory = IsDirectory(sPath);
	const char *sWhy = TrashBin::IsInside(sPath) ? "" : "This can not go to the Trash Bin. ";
	bool bForever = !TrashBin::CanPut(sPath);
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	bool bGood = bForever || TrashBin::Put(sPath, &Operation);
	if(!bGood && Operation.uError == SFSERROR_DISK_FULL)
	{
		bForever = true;
		sWhy = "There is not enough room for this in the Trash Bin. ";
	}
	if(bForever)
	{
		char sQuestion[FILE_MAX_NAME + 160];
		snprintf(sQuestion, sizeof(sQuestion), "%sDelete \"%s\"%s for good? It can not be restored.", sWhy,
			this->Files.SelectedText(), bDirectory ? " and everything in it" : "");
		if(MessageBox::Show(this, sQuestion, "Delete", MB_YESNO, ICON_WARNING) != DIALOG_YES)
		{
			return;
		}
		memset(&Operation, 0, sizeof(Operation));
		bGood = FileSystem::DeleteTree(sPath, &Operation);
	}
	if(!bGood)
	{
		char sMessage[APPLICATION_MAX_PATH + 96];
		snprintf(sMessage, sizeof(sMessage), "%s could not be deleted: %s", sPath, FileSystem::ErrorText(Operation.uError));
		MessageBox::Show(this, sMessage, this->Text(), MB_OK, ICON_ERROR);
	}
	else if(strcmpi(this->Name.Text(), this->Files.SelectedText()) == 0)
	{
		this->Name.SetText("");
	}
	this->Load(this->sDirectory);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

int FileDialog::MarkedFiles(void)
{
	int iMarked = 0;
	for(int iItem = 0; iItem < this->Files.Count(); iItem++)
	{
		iMarked += (this->Files.IsSelected(iItem) && this->Files.ItemTag(iItem) == TAG_FILE) ? 1 : 0;
	}
	return iMarked;
}

void FileDialog::OnSelected(Component *pSender)
{
	if(this->bLoading)
	{
		return;
	}
	int iItem = this->Files.SelectedIndex();
	if(this->Files.MultiSelect())
	{
		const int iMarked = this->MarkedFiles();
		if(iMarked > 1)
		{
			snprintf(this->sMarked, sizeof(this->sMarked), "%d files", iMarked);
			this->Name.SetText(this->sMarked);
			return;
		}
		//What the name said about several is not true anymore.
		if(this->sMarked[0] && strcmp(this->Name.Text(), this->sMarked) == 0)
		{
			this->Name.SetText("");
		}
		this->sMarked[0] = 0;
		//The current item need not be the selected one.
		for(int iOther = 0; iMarked == 1 && iOther < this->Files.Count(); iOther++)
		{
			iItem = (this->Files.IsSelected(iOther) && this->Files.ItemTag(iOther) == TAG_FILE) ? iOther : iItem;
		}
		if(iItem >= 0 && !this->Files.IsSelected(iItem))
		{
			return;
		}
	}
	if(iItem >= 0 && this->Files.ItemTag(iItem) == (this->bDirectories ? TAG_DIRECTORY : TAG_FILE))
	{
		this->Name.SetText(this->Files.ItemText(iItem));
	}
}

bool FileDialog::AcceptMarked(void)
{
	const int iMarked = this->Files.MultiSelect() ? this->MarkedFiles() : 0;
	if(iMarked < 2 || !this->sMarked[0] || strcmp(this->Name.Text(), this->sMarked) != 0)
	{
		return false;
	}
	this->ForgetMany();
	this->pMany = (char *)malloc(iMarked * APPLICATION_MAX_PATH);
	if(!this->pMany)
	{
		MessageBox::Show(this, "There is not enough memory for that many files.", this->Text(), MB_OK, ICON_ERROR);
		return true;
	}
	for(int iItem = 0; iItem < this->Files.Count() && this->iMany < iMarked; iItem++)
	{
		if(this->Files.IsSelected(iItem) && this->Files.ItemTag(iItem) == TAG_FILE)
		{
			char *sPath = this->pMany + this->iMany * APPLICATION_MAX_PATH;
			JoinPath(sPath, this->sDirectory, this->Files.ItemText(iItem));
			RecentItems::AddOwnFile(sPath);
			this->iMany++;
		}
	}
	strcpy(this->sResult, this->pMany);
	this->SetDialogResult(DIALOG_OK);
	return true;
}

void FileDialog::OnActivated(Component *pSender)
{
	const int iItem = this->Files.SelectedIndex();
	if(iItem < 0)
	{
		return;
	}
	if(this->Files.ItemTag(iItem) == TAG_DIRECTORY)
	{
		char sPath[APPLICATION_MAX_PATH];
		JoinPath(sPath, this->sDirectory, this->Files.ItemText(iItem));
		this->Load(sPath);
	}
	else if(!this->AcceptMarked())
	{
		this->Name.SetText(this->Files.ItemText(iItem));
		this->Accept();
	}
}

void FileDialog::OnOk(Component *pSender)
{
	//With a directory selected in the list and no name: open the directory.
	const int iItem = this->Files.SelectedIndex();
	if(!this->bDirectories && !this->Name.Text()[0] && iItem >= 0 && this->Files.ItemTag(iItem) == TAG_DIRECTORY)
	{
		this->OnActivated(NULL);
		return;
	}
	this->Accept();
}

void FileDialog::OnClosed(void)
{
	this->bLoaded = false;
	this->Path.EndEdit();
	Form::OnClosed();
}

bool FileDialog::OnKeyDown(const KEYPRESS *pKey)
{
	if(pKey->uKey == KEY_L && (pKey->uModifiers & KEYMOD_CTRL))
	{
		this->Path.Edit();
		return true;
	}
	if(pKey->uKey == KEY_DELETE && this->Files.Focused())
	{
		this->OnDelete(NULL);
		return true;
	}
	if(pKey->uKey == KEY_BACKSPACE && !this->Name.Focused())
	{
		this->OnUp(NULL);
		return true;
	}
	return false;
}

void FileDialog::Accept(void)
{
	const char *sName = this->Name.Text();
	if(this->AcceptMarked())
	{
		return;
	}
	if(this->bDirectories)
	{
		char sChosen[APPLICATION_MAX_PATH];
		char sFull[APPLICATION_MAX_PATH];
		bool bPath = false;
		for(const char *pChar = sName; *pChar; pChar++)
		{
			bPath = bPath || *pChar == ':' || *pChar == '\\';
		}
		JoinPath(sChosen, this->sDirectory, sName);
		const char *sWanted = !sName[0] ? this->sDirectory : bPath ? sName : sChosen;
		if(!FullPath(sWanted, sFull) || !IsDirectory(sFull))
		{
			MessageBox::Show(this, "That is not a directory.", this->Text(), MB_OK, ICON_ERROR);
			return;
		}
		strcpy(this->sResult, sFull);
		this->SetDialogResult(DIALOG_OK);
		return;
	}
	if(!sName[0])
	{
		return;
	}
	//A name with a disk or a "\" is a path of its own, else it is in the directory.
	char sPath[APPLICATION_MAX_PATH];
	bool bPath = false;
	for(const char *pChar = sName; *pChar; pChar++)
	{
		bPath = bPath || *pChar == ':' || *pChar == '\\';
	}
	char sJoined[APPLICATION_MAX_PATH];
	JoinPath(sJoined, this->sDirectory, sName);
	if(!FullPath(bPath ? sName : sJoined, sPath))
	{
		MessageBox::Show(this, "That path is too long.", this->Text(), MB_OK, ICON_ERROR);
		return;
	}
	if(IsDirectory(sPath))
	{
		this->Name.SetText("");
		this->Load(sPath);
		return;
	}
	SYSFILEINFO Info;
	//A name without an extension gets one. To open, only if there is no file with the name as it is.
	const char *sAdded = this->AddedExtension();
	if(sAdded[0] && !HasExtension(sPath) && strlen(sPath) + strlen(sAdded) < APPLICATION_MAX_PATH)
	{
		char sWith[APPLICATION_MAX_PATH];
		snprintf(sWith, sizeof(sWith), "%s%s", sPath, sAdded);
		if(this->bSave || (!FileSystem::GetFileInfo(sPath, &Info) && FileSystem::GetFileInfo(sWith, &Info)))
		{
			strcpy(sPath, sWith);
		}
	}
	const bool bExists = FileSystem::GetFileInfo(sPath, &Info);
	if(!this->bSave && !bExists)
	{
		char sMessage[APPLICATION_MAX_PATH + 48];
		snprintf(sMessage, sizeof(sMessage), "There is no file %s.", sPath);
		MessageBox::Show(this, sMessage, this->Text(), MB_OK, ICON_ERROR);
		return;
	}
	if(this->bSave && bExists)
	{
		char sMessage[APPLICATION_MAX_PATH + 48];
		snprintf(sMessage, sizeof(sMessage), "%s already exists. Replace it?", sPath);
		if(MessageBox::Show(this, sMessage, this->Text(), MB_YESNO, ICON_WARNING) != DIALOG_YES)
		{
			return;
		}
	}
	strcpy(this->sResult, sPath);
	RecentItems::AddOwnFile(sPath); //One to save is not there yet.
	this->SetDialogResult(DIALOG_OK);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void FileDialog::ReservedFileDialog1(void) {}
void FileDialog::ReservedFileDialog2(void) {}
void FileDialog::ReservedFileDialog3(void) {}
void FileDialog::ReservedFileDialog4(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
