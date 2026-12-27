////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILETRANSFER_CPP_
#define _FILETOOLS_FILETRANSFER_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Copying, moving and deleting files for FileCommands. All questions come first, then a FileJob does the work.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "../Trash/Trash.h"

#include "FileCommands.h"
#include "FileJob.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct _tag_Transfer_Step {
	bool bRename;			//On the same disk: only the directories change.
	bool bReplace;			//Something else is there, that is deleted first.
	bool bMerge;			//A directory is there, that it goes into.
	bool bDone;
} TRANSFERSTEP;

typedef struct _tag_Transfer {
	PathList From;
	PathList To;
	TRANSFERSTEP *pSteps;
	uint uSteps;
	bool bMove;
} TRANSFER;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool DeleteOne(FileJob *pJob, const char *sPath)
{
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	if(!FileSystem::DeleteTree(sPath, &Operation))
	{
		pJob->Fail(&Operation);
		return false;
	}
	return true;
}

static void TransferWork(FileJob *pJob, void *pArgument)
{
	TRANSFER *pTransfer = (TRANSFER *)pArgument;
	FILEOPERATION Operation;
	memset(&Operation, 0, sizeof(Operation));
	Operation.OnProgress = FileJob::OnFile;
	Operation.pUserData = pJob;
	Operation.bKeepTimes = pTransfer->bMove;
	pJob->SetWhat("Counting the files");
	for(uint uStep = 0; uStep < pTransfer->uSteps && !pJob->Canceled(); uStep++)
	{
		if(!pTransfer->pSteps[uStep].bRename)
		{
			(void)FileSystem::CountTree(pTransfer->From.Get(uStep), &Operation); //A failure comes again when it is copied.
		}
	}
	pJob->SetWhat(pTransfer->bMove ? "Moving" : "Copying");
	for(uint uStep = 0; uStep < pTransfer->uSteps && !pJob->Canceled(); uStep++)
	{
		TRANSFERSTEP *pStep = &pTransfer->pSteps[uStep];
		const char *sFrom = pTransfer->From.Get(uStep);
		const char *sTo = pTransfer->To.Get(uStep);
		if(pStep->bReplace && !DeleteOne(pJob, sTo))
		{
			return;
		}
		if(pStep->bRename)
		{
			if(!FileSystem::Rename(sFrom, sTo))
			{
				char sText[APPLICATION_MAX_PATH + 128];
				snprintf(sText, sizeof(sText), "Could not move %s:\n%s.", sFrom, FileSystem::LastErrorText());
				pJob->Fail(sText);
				return;
			}
		}
		else if(!FileSystem::CopyTree(sFrom, sTo, &Operation))
		{
			pJob->Fail(&Operation);
			if(!pStep->bMerge)
			{
				(void)FileSystem::DeleteTree(sTo, NULL); //What was copied of it. The original is still complete.
			}
			return;
		}
		else if(pTransfer->bMove && !DeleteOne(pJob, sFrom))
		{
			return;
		}
		pStep->bDone = true;
	}
}

//A copy in the same directory gets another name: "Notes - Copy.txt".
static void CopyName(const char *sDirectory, const char *sName, bool bDirectory, char *sOut)
{
	char sBase[FILE_MAX_NAME];
	char sExtension[FILE_MAX_NAME] = "";
	strcpy(sBase, sName);
	const int iDot = LastIndexOf(sBase, '.');
	if(iDot > 0 && !bDirectory)
	{
		strcpy(sExtension, sBase + iDot);
		sBase[iDot] = '\0';
	}
	for(int iNumber = 1; iNumber < 100; iNumber++)
	{
		char sNew[FILE_MAX_NAME + 32];
		if(iNumber == 1)
		{
			snprintf(sNew, sizeof(sNew), "%s - Copy%s", sBase, sExtension);
		}
		else{
			snprintf(sNew, sizeof(sNew), "%s - Copy (%d)%s", sBase, iNumber, sExtension);
		}
		FilePaths::Join(sOut, sDirectory, sNew);
		if(!FilePaths::Exists(sOut))
		{
			return;
		}
	}
}

/*
	Copies or moves files and directories into sDirectory. Moving on the same disk only changes the directories, which is instant.
		Moving to another disk copies, and deletes the original only if the copy succeeded. Two directories with the same name become one.
*/
void FileCommands::Transfer(const char *const *sPaths, uint uCount, const char *sTarget, bool bMove)
{
	Form *pOwner = this->pView->OwnerForm();
	const char *sCaption = bMove ? "Move" : "Copy";
	char sDirectory[APPLICATION_MAX_PATH];
	char sTo[APPLICATION_MAX_PATH];
	char sParent[APPLICATION_MAX_PATH];
	char sText[2 * APPLICATION_MAX_PATH];
	strcpy(sDirectory, sTarget);	//It can change while a question waits.

	TRANSFER *pTransfer = new TRANSFER;
	pTransfer->pSteps = (TRANSFERSTEP *)calloc(uCount ? uCount : 1, sizeof(TRANSFERSTEP));
	pTransfer->uSteps = 0;
	pTransfer->bMove = bMove;
	bool bStop = !pTransfer->pSteps;
	for(uint uPath = 0; uPath < uCount && !bStop; uPath++)
	{
		const char *sFrom = sPaths[uPath];
		const char *sName = FilePaths::NameOf(sFrom);
		if(TrashBin::IsTrash(sFrom))
		{
			continue;	//It stays where it is.
		}
		SYSFILEINFO Source;
		SYSFILEINFO Target;
		if(!FileSystem::GetFileInfo(sFrom, &Source))
		{
			this->Fail("Could not find", sFrom);
			bStop = true;
			break;
		}
		FilePaths::Join(sTo, sDirectory, sName);
		FilePaths::ParentOf(sFrom, sParent);
		const bool bSameDirectory = strcmpi(sParent, sDirectory) == 0;
		if(bSameDirectory && bMove)
		{
			continue; //It is already there.
		}
		//Into itself, or instead of a directory that it is in.
		if(FilePaths::IsInside(sDirectory, sFrom) || (!bSameDirectory && FilePaths::IsInside(sFrom, sTo)))
		{
			snprintf(sText, sizeof(sText), "\"%s\" can not be %s there: one of them is in the other.", sName, bMove ? "moved" : "copied");
			MessageBox::Show(pOwner, sText, sCaption, MB_OK, ICON_ERROR);
			bStop = true;
			break;
		}

		TRANSFERSTEP *pStep = &pTransfer->pSteps[pTransfer->uSteps];
		const bool bDirectory = (Source.uAttributes & FILEATTRIB_DIRECTORY) != 0;
		pStep->bRename = bMove && ToUpper(sFrom[0]) == ToUpper(sDirectory[0]);
		if(bSameDirectory)
		{
			CopyName(sDirectory, sName, bDirectory, sTo);
		}
		else if(FileSystem::GetFileInfo(sTo, &Target))
		{
			const bool bToDirectory = (Target.uAttributes & FILEATTRIB_DIRECTORY) != 0;
			if(bDirectory && bToDirectory)
			{
				pStep->bMerge = true;
				pStep->bRename = false;
			}
			else{
				snprintf(sText, sizeof(sText), "\"%s\" already exists in %s. Replace it%s? No skips it.", sName, sDirectory,
					bToDirectory ? " and everything in it" : "");
				const int iAnswer = MessageBox::Show(pOwner, sText, "Replace", MB_YESNOCANCEL, ICON_QUESTION);
				if(iAnswer == DIALOG_NO)
				{
					pStep->bRename = false;
					continue;
				}
				if(iAnswer != DIALOG_YES)
				{
					bStop = true;
					break;
				}
				//A copy of a file replaces the old one itself, when it is complete.
				pStep->bReplace = pStep->bRename || bDirectory || bToDirectory;
				pStep->bMerge = !pStep->bReplace;
			}
		}
		if(!pTransfer->From.Add(sFrom) || !pTransfer->To.Add(sTo))
		{
			bStop = true;
			break;
		}
		pTransfer->uSteps++;
	}

	if(!bStop && pTransfer->uSteps)
	{
		(void)FileJob::Run(pOwner, sCaption, TransferWork, pTransfer);
		char sLast[FILE_MAX_NAME] = "";
		for(uint uStep = 0; uStep < pTransfer->uSteps; uStep++)
		{
			if(!pTransfer->pSteps[uStep].bDone)
			{
				continue;
			}
			if(bMove)
			{
				this->pView->FileMoved(pTransfer->From.Get(uStep), pTransfer->To.Get(uStep));
			}
			strcpy(sLast, FilePaths::NameOf(pTransfer->To.Get(uStep)));
		}
		//One that went to another directory than the displayed one is not there to select.
		char sCurrent[APPLICATION_MAX_PATH];
		this->pView->CurrentDirectory(sCurrent);
		this->pView->FilesChanged((sLast[0] && strcmpi(sCurrent, sDirectory) == 0) ? sLast : NULL);
	}
	//What was taken out of the Trash Bin has nothing left there.
	if(bMove && uCount && TrashBin::IsInside(sPaths[0]))
	{
		TrashList Left;
		(void)TrashBin::List(&Left);
	}
	free(pTransfer->pSteps);
	delete pTransfer;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
