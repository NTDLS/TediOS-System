////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_FILEJOB_CPP_
#define _FILETOOLS_FILEJOB_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    A thread that works on files, and the form with its progress. See FileJob.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "FileJob.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SHOW_AFTER		400			//Milliseconds. What is faster displays nothing.
#define JOB_STACK		(256 * 1024)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

FileJob::FileJob(const char *sCaption)
{
	this->pWork = NULL;
	this->pArgument = NULL;
	memset(&this->Done, 0, sizeof(this->Done));
	memset(&this->Lock, 0, sizeof(this->Lock));
	this->uCancel = 0;
	this->bEnding = false;
	this->sWhat[0] = '\0';
	this->sName[0] = '\0';
	this->uPercent = 0;
	this->sError = NULL;

	this->SetText(sCaption);
}

FileJob::~FileJob(void)
{
	free(this->sError);
}

int FileJob::Thread(void *pArgument)
{
	FileJob *pJob = (FileJob *)pArgument;
	pJob->pWork(pJob, pJob->pArgument);
	pJob->Done.Set();	//The last use of it: Run() deletes it.
	return 0;
}

bool FileJob::Run(Form *pOwner, const char *sCaption, FILEWORK pWork, void *pArgument, bool *pCanceled)
{
	FileJob *pJob = new FileJob(sCaption);
	pJob->pWork = pWork;
	pJob->pArgument = pArgument;
	uint uId;
	if(!CreateThread(Thread, pJob, &uId, JOB_STACK))
	{
		(void)Thread(pJob);		//Without a thread, nothing else goes on meanwhile.
	}
	if(!pJob->Done.Wait(SHOW_AFTER) && !pJob->Done.IsSet())
	{
		pJob->Update();
		pJob->Clock.Start();
		(void)pJob->ShowDialog(pOwner);
		pJob->Clock.Stop();
		if(!pJob->Done.IsSet())
		{
			(void)AtomicSwap(&pJob->uCancel, 1);	//The application exits.
		}
	}
	while(!pJob->Done.IsSet())
	{
		if(!pJob->Done.Wait(100))
		{
			Sleep(10);	//CTRL+C does not wait.
		}
	}
	pJob->bEnding = true;
	pJob->Close();

	const bool bCanceled = pJob->uCancel != 0;
	const bool bResult = !bCanceled && !pJob->sError;
	if(pJob->sError)
	{
		MessageBox::Show(pOwner, pJob->sError, sCaption, MB_OK, ICON_ERROR);
	}
	delete pJob;
	if(pCanceled)
	{
		*pCanceled = bCanceled;
	}
	return bResult;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The form:

bool FileJob::OnClosing(void)
{
	if(!this->bEnding)
	{
		this->OnCancel(this);	//The work ends first.
	}
	return this->bEnding;
}

void FileJob::OnCancel(Component *pSender)
{
	(void)AtomicSwap(&this->uCancel, 1);
	this->Cancel.SetEnabled(false);
}

void FileJob::OnTimer(Component *pSender)
{
	if(this->Done.IsSet())
	{
		this->bEnding = true;
		this->Close();
		return;
	}
	this->Update();
}

void FileJob::Update(void)
{
	char sText[FILE_MAX_NAME + 40];
	MutexGuard Guard(&this->Lock);
	snprintf(sText, sizeof(sText), this->uCancel ? "Canceling..." : "%s...", this->sWhat);
	this->What.SetText(sText);
	this->Name.SetText(this->sName);
	this->Bar.SetValue(this->uPercent);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//For the work:

void FileJob::SetWhat(const char *sNew)
{
	MutexGuard Guard(&this->Lock);
	strncpy(this->sWhat, sNew, sizeof(this->sWhat) - 1);
	this->sWhat[sizeof(this->sWhat) - 1] = '\0';
}

bool FileJob::Progress(const char *sNew, ui64 uDone, ui64 uTotal)
{
	MutexGuard Guard(&this->Lock);
	strncpy(this->sName, sNew, sizeof(this->sName) - 1);
	this->sName[sizeof(this->sName) - 1] = '\0';
	const uint uNew = (uTotal == 0) ? 0 : (uint)((uTotal > 0x1000000) ? uDone / (uTotal / 100) : uDone * 100 / uTotal);
	this->uPercent = (uNew > 100) ? 100 : uNew;
	return this->uCancel == 0;
}

void FileJob::Fail(const char *sText)
{
	MutexGuard Guard(&this->Lock);
	if(!this->sError)
	{
		this->sError = DuplicateText(sText);
	}
}

void FileJob::Fail(const FILEOPERATION *pOperation)
{
	if(pOperation->uError != SFSERROR_CANCELED)
	{
		char sText[APPLICATION_MAX_PATH + 128];
		snprintf(sText, sizeof(sText), "%s %s:\n%s.", pOperation->sFailed, pOperation->sPath, FileSystem::ErrorText(pOperation->uError));
		this->Fail(sText);
	}
}

bool FileJob::OnFile(FILEOPERATION *pOperation)
{
	return ((FileJob *)pOperation->pUserData)->Progress(FilePaths::NameOf(pOperation->sPath), pOperation->uDone, pOperation->uTotal);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void FileJob::ReservedFileJob1(void) {}
void FileJob::ReservedFileJob2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
