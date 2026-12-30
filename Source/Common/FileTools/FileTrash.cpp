////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILETRASH_CPP_
#define _FILETOOLS_FILETRASH_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Deleting files, into the Trash Bin or for good, restoring them and emptying it: the part of FileCommands for the Trash Bin. See FileCommands.h, and
        Trash.h for the trash itself.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Trash/Trash.h"

#include "FileCommands.h"
#include "FileJob.h"
#include "ViewSettings.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Deletion {
	PathList Paths;
	uint uDone;
	bool bForever;
	bool bNoRoom;			//The next one does not fit in the trash.
} DELETION;

static void DeleteWork(FileJob *pJob, void *pArgument)
{
	DELETION *pDeletion = (DELETION *)pArgument;
	pJob->SetWhat("Deleting");
	for(; pDeletion->uDone < pDeletion->Paths.Count(); pDeletion->uDone++)
	{
		const char *sPath = pDeletion->Paths.Get(pDeletion->uDone);
		if(!pJob->Progress(FilePaths::NameOf(sPath), pDeletion->uDone, pDeletion->Paths.Count()))
		{
			return;
		}
		FILEOPERATION Operation;
		memset(&Operation, 0, sizeof(Operation));
		Operation.OnProgress = FileJob::OnFile;
		Operation.pUserData = pJob;
		if(pDeletion->bForever)
		{
			Operation.uDone = pDeletion->uDone;		//Deleting does not count itself.
			Operation.uTotal = pDeletion->Paths.Count();
		}
		if(!(pDeletion->bForever ? FileSystem::DeleteTree(sPath, &Operation) : TrashBin::Put(sPath, &Operation)))
		{
			//The disk can also get full in the middle: then nothing has happened to the original either.
			pDeletion->bNoRoom = !pDeletion->bForever && Operation.uError == SFSERROR_DISK_FULL;
			if(!pDeletion->bNoRoom)
			{
				pJob->Fail(&Operation);
			}
			return;
		}
	}
}

//The question before something is deleted for good. sWhy can be "".
static bool AskForever(Form *pOwner, const PathList *pPaths, uint uFirst, const char *sWhy)
{
	const uint uCount = pPaths->Count() - uFirst;
	bool bDirectory = false;	//Any of them.
	for(uint uPath = uFirst; uPath < pPaths->Count() && !bDirectory; uPath++)
	{
		bDirectory = FilePaths::IsDirectory(pPaths->Get(uPath));
	}
	char sQuestion[FILE_MAX_NAME + 256];
	if(uCount > 1)
	{
		snprintf(sQuestion, sizeof(sQuestion), "%sDelete these %u items%s for good? They can not be restored.", sWhy, uCount,
			bDirectory ? ", and everything in the directories," : "");
	}
	else{
		snprintf(sQuestion, sizeof(sQuestion), "%sDelete \"%s\"%s for good? It can not be restored.", sWhy, FilePaths::NameOf(pPaths->Get(uFirst)),
			bDirectory ? " and everything in it" : "");
	}
	return MessageBox::Show(pOwner, sQuestion, "Delete", MB_YESNO, ICON_WARNING) == DIALOG_YES;
}

//Only when the user wants to be asked, see VIEW_CONFIRM_TRASH.
static bool AskTrash(Form *pOwner, const PathList *pPaths)
{
	char sWhat[FILE_MAX_NAME];
	char sQuestion[FILE_MAX_NAME + 64];
	pPaths->Describe(sWhat, sizeof(sWhat));
	snprintf(sQuestion, sizeof(sQuestion), "Move %s to the Trash Bin?", sWhat);
	return MessageBox::Show(pOwner, sQuestion, "Delete", MB_YESNO, ICON_QUESTION) == DIALOG_YES;
}

/*
	Moves files to the Trash Bin. That can be undone, so there is a question only if the user wants one. There is one before deleting for good: when the user wants that, for what is
		in the trash already, and for what the trash can not have.
*/
void FileCommands::Discard(const char *const *sPaths, uint uCount, bool bForever)
{
	Form *pOwner = this->pView->OwnerForm();
	DELETION *pDeletion = new DELETION;
	pDeletion->uDone = 0;
	pDeletion->bForever = bForever;
	pDeletion->bNoRoom = false;
	const char *sWhy = "";
	for(uint uPath = 0; uPath < uCount; uPath++)
	{
		if(TrashBin::IsTrash(sPaths[uPath]))
		{
			continue;	//The Trash Bin itself.
		}
		(void)pDeletion->Paths.Add(sPaths[uPath]);
		if(!bForever && !TrashBin::CanPut(sPaths[uPath]))
		{
			pDeletion->bForever = true;
			sWhy = TrashBin::IsInside(sPaths[uPath]) ? "" : "This can not go to the Trash Bin. ";
		}
	}
	bool bGo = pDeletion->Paths.Count() != 0;
	if(bGo && pDeletion->bForever)
	{
		bGo = AskForever(pOwner, &pDeletion->Paths, 0, sWhy);
	}
	else if(bGo && ViewSettings::Get(VIEW_CONFIRM_TRASH))
	{
		bGo = AskTrash(pOwner, &pDeletion->Paths);
	}
	if(bGo)
	{
		const bool bTrash = !pDeletion->bForever;
		bool bGood = FileJob::Run(pOwner, "Delete", DeleteWork, pDeletion);
		if(bGood && pDeletion->bNoRoom)
		{
			pDeletion->bNoRoom = false;
			pDeletion->bForever = true;
			bGood = AskForever(pOwner, &pDeletion->Paths, pDeletion->uDone, "There is not enough room for this in the Trash Bin. ")
				&& FileJob::Run(pOwner, "Delete", DeleteWork, pDeletion);
		}
		for(uint uPath = 0; uPath < pDeletion->uDone; uPath++)
		{
			this->pView->FileMoved(pDeletion->Paths.Get(uPath), NULL);
		}
		this->pView->FilesChanged(NULL);
		if(bGood)
		{
			char sWhat[FILE_MAX_NAME];
			char sText[FILE_MAX_NAME + 64];
			pDeletion->Paths.Describe(sWhat, sizeof(sWhat));
			snprintf(sText, sizeof(sText), (bTrash && !pDeletion->bForever) ? "Moved %s to the Trash Bin." : "Deleted %s.", sWhat);
			this->pView->ShowStatus(sText);
		}
	}
	delete pDeletion;
}

void FileCommands::Delete(bool bForever)
{
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	this->Discard(Selected.All(), Selected.Count(), bForever);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Restoration {
	TrashList Items;		//Everything in the trash.
	PathList Paths;			//Where those are that are restored.
	bool *pReplace;			//Something else is where it was, that goes to the trash.
	uint uDone;
	char sLast[APPLICATION_MAX_PATH];	//Where the last one is now.
} RESTORATION;

static void RestoreWork(FileJob *pJob, void *pArgument)
{
	RESTORATION *pRestoration = (RESTORATION *)pArgument;
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	Operation.OnProgress = FileJob::OnFile;
	Operation.pUserData = pJob;
	pJob->SetWhat("Restoring");
	for(; pRestoration->uDone < pRestoration->Paths.Count() && !pJob->Canceled(); pRestoration->uDone++)
	{
		const TRASHITEM *pItem = pRestoration->Items.Find(pRestoration->Paths.Get(pRestoration->uDone));
		char *sTo = pRestoration->sLast;
		strcpy(sTo, pItem->sOriginal);
		if(pRestoration->pReplace[pRestoration->uDone] && FilePaths::Exists(sTo) && !TrashBin::Put(sTo, &Operation))
		{
			pJob->Fail(&Operation);
			return;
		}
		//Also when two that are restored were at the same place.
		if(!TrashBin::FreePath(pItem->sOriginal, sTo))
		{
			strcpy(sTo, pItem->sOriginal);	//Too long: the error says that it exists.
		}
		if(!TrashBin::Restore(pItem, sTo, &Operation))
		{
			pJob->Fail(&Operation);
			return;
		}
	}
}

void FileCommands::Restore(void)
{
	Form *pOwner = this->pView->OwnerForm();
	PathList Selected;
	this->pView->SelectedFiles(&Selected);
	RESTORATION *pRestoration = new RESTORATION;
	pRestoration->uDone = 0;
	pRestoration->sLast[0] = '\0';
	pRestoration->pReplace = (bool *)calloc(Selected.Count() + 1, sizeof(bool));
	bool bStop = !pRestoration->pReplace;
	if(!bStop && !TrashBin::List(&pRestoration->Items))
	{
		MessageBox::Show(pOwner, "The Trash Bin could not be read.", "Restore", MB_OK, ICON_ERROR);
		bStop = true;
	}
	for(uint uPath = 0; uPath < Selected.Count() && !bStop; uPath++)
	{
		const TRASHITEM *pItem = pRestoration->Items.Find(Selected.Get(uPath));
		if(!pItem)
		{
			continue;	//Another application was faster.
		}
		if(FilePaths::Exists(pItem->sOriginal))
		{
			char sParent[APPLICATION_MAX_PATH];
			char sText[2 * APPLICATION_MAX_PATH];
			FilePaths::ParentOf(pItem->sOriginal, sParent);
			snprintf(sText, sizeof(sText), "There is another \"%s\" in %s now. Replace it? Then that one goes to the Trash Bin. No keeps both, with "
				"another name for this one.", FilePaths::NameOf(pItem->sOriginal), sParent);
			const int iAnswer = MessageBox::Show(pOwner, sText, "Restore", MB_YESNOCANCEL, ICON_QUESTION);
			bStop = iAnswer != DIALOG_YES && iAnswer != DIALOG_NO;
			pRestoration->pReplace[pRestoration->Paths.Count()] = iAnswer == DIALOG_YES;
		}
		bStop = bStop || !pRestoration->Paths.Add(pItem->sPath);
	}
	if(!bStop && pRestoration->Paths.Count())
	{
		const bool bGood = FileJob::Run(pOwner, "Restore", RestoreWork, pRestoration);
		this->pView->FilesChanged(NULL);
		if(bGood)
		{
			char sText[APPLICATION_MAX_PATH + 32];
			if(pRestoration->uDone == 1)
			{
				snprintf(sText, sizeof(sText), "Restored %s.", pRestoration->sLast);
			}
			else{
				snprintf(sText, sizeof(sText), "Restored %u items.", pRestoration->uDone);
			}
			this->pView->ShowStatus(sText);
		}
	}
	free(pRestoration->pReplace);
	delete pRestoration;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void EmptyWork(FileJob *pJob, void *pArgument)
{
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	Operation.OnProgress = FileJob::OnFile;
	Operation.pUserData = pJob;
	pJob->SetWhat("Deleting");
	if(!TrashBin::Empty(&Operation))
	{
		pJob->Fail(&Operation);
	}
}

void FileCommands::EmptyTrash(void)
{
	Form *pOwner = this->pView->OwnerForm();
	TrashList Items;
	(void)TrashBin::List(&Items);	//Only for the question.
	char sQuestion[FILE_MAX_NAME + 128];
	if(Items.Count() == 1)
	{
		snprintf(sQuestion, sizeof(sQuestion), "Empty the Trash Bin? \"%s\" is deleted for good.", FilePaths::NameOf(Items.Get(0)->sOriginal));
	}
	else if(Items.Count())
	{
		snprintf(sQuestion, sizeof(sQuestion), "Empty the Trash Bin? The %u items in it are deleted for good.", Items.Count());
	}
	else{
		snprintf(sQuestion, sizeof(sQuestion), "Empty the Trash Bin? Everything in it is deleted for good.");
	}
	if(MessageBox::Show(pOwner, sQuestion, "Trash Bin", MB_YESNO, ICON_WARNING) != DIALOG_YES)
	{
		return;
	}
	const bool bGood = FileJob::Run(pOwner, "Trash Bin", EmptyWork, NULL);
	this->pView->FilesChanged(NULL);
	if(bGood)
	{
		this->pView->ShowStatus("The Trash Bin is empty.");
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
