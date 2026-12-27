////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _MCPSERV_TEXTFILE_CPP_
#define _MCPSERV_TEXTFILE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    TextFile, see TextFile.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/Crc32.h"

#include "TextFile.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define MAX_FILE			(64ull * 1024 * 1024)
#define BINARY_CHECK		4096u

class KnownFile {
public:
	KnownFile(void) : uCheck(0), uLength(0) { }
	String Path;
	uint uCheck;		//Crc32()
	uint uLength;
};

static Mutex gKnownLock;	//Two clients can work at the same time.

//Made by the first call: nothing calls the constructor of a global object.
static ::List<KnownFile> *Known(void)
{
	static ::List<KnownFile> *pKnown = NULL;
	if(!pKnown)
	{
		pKnown = new ::List<KnownFile>();
	}
	return pKnown;
}

//With gKnownLock. NULL if it is not there.
static KnownFile *FindKnown(const char *sPath)
{
	::List<KnownFile> *pKnown = Known();
	for(uint uFile = 0; uFile < pKnown->Count(); uFile++)
	{
		if((*pKnown)[uFile].Path.IsSameName(sPath))
		{
			return &(*pKnown)[uFile];
		}
	}
	return NULL;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

TextFile::TextFile(void)
{
	this->pText = NULL;
	this->uLength = 0;
}

TextFile::~TextFile(void)
{
	free(this->pText);
}

bool TextFile::IsBinary(const char *pText, uint uLength)
{
	uLength = (uLength < BINARY_CHECK) ? uLength : BINARY_CHECK;
	for(uint uByte = 0; uByte < uLength; uByte++)
	{
		if(!pText[uByte])
		{
			return true;
		}
	}
	return false;
}

bool TextFile::Load(ToolCall *pCall, const char *sPath)
{
	free(this->pText);
	this->pText = NULL;
	this->uLength = 0;
	File Source;
	if(!Source.Open(sPath, FILE_READ | FILE_SHARED) && !Source.Open(sPath, FILE_READ))
	{
		return pCall->Fail("%s: %s", sPath, FileSystem::LastErrorText());
	}
	const ui64 uSize = Source.Size();
	if(uSize > MAX_FILE)
	{
		return pCall->Fail("%s has %llu MB: get it with HTTP, /files/%s.", sPath, uSize >> 20, sPath);
	}
	this->pText = (char *)malloc((uint)uSize + 1);
	const uint uRead = this->pText ? Source.Read(this->pText, (uint)uSize) : 0;
	if(!this->pText || uRead != (uint)uSize)
	{
		return pCall->Fail("%s could not be read: %s", sPath, this->pText ? FileSystem::LastErrorText() : "not enough memory");
	}
	this->pText[uRead] = '\0';
	this->uLength = uRead;
	if(IsBinary(this->pText, uRead))
	{
		return pCall->Fail("%s is no text, it has %u bytes. Get it with HTTP: /files/%s", sPath, uRead, sPath);
	}
	return true;
}

bool TextFile::HasReturns(void) const
{
	const int iEnd = this->pText ? IndexOf(this->pText, '\n') : -1;
	return iEnd > 0 && this->pText[iEnd - 1] == '\r';
}

bool TextFile::Save(ToolCall *pCall, const char *sPath, const char *pText, uint uLength)
{
	char sTemporary[APPLICATION_MAX_PATH];
	File Target;
	if(!FileSystem::MakeTemporary(sPath, sTemporary) || !Target.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return pCall->Fail("%s can not be written: %s", sPath, FileSystem::LastErrorText());
	}
	const bool bWritten = !uLength || Target.Write(pText, uLength) == uLength;
	const char *sError = bWritten ? NULL : FileSystem::LastErrorText();
	Target.Close();
	if(bWritten && FileSystem::Replace(sTemporary, sPath))
	{
		Remember(sPath, pText, uLength);
		return true;
	}
	sError = sError ? sError : FileSystem::LastErrorText();
	(void)FileSystem::DeleteFile(sTemporary);
	return pCall->Fail("%s could not be written: %s", sPath, sError);
}

void TextFile::AddWithEnds(TextBuffer *pOut, const char *sText, bool bReturns)
{
	for(; *sText; sText++)
	{
		if(*sText == '\r' && sText[1] == '\n')
		{
			continue;
		}
		if(*sText == '\n' && bReturns)
		{
			pOut->Add('\r');
		}
		pOut->Add(*sText);
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What the client knows.

void TextFile::Remember(const char *sPath, const char *pText, uint uLength)
{
	const uint uCheck = Crc32(0, (const byte *)pText, uLength);
	MutexGuard Guard(&gKnownLock);
	KnownFile *pFile = FindKnown(sPath);
	if(!pFile)
	{
		KnownFile New;
		New.Path = sPath;
		Known()->Add(New);
		pFile = FindKnown(sPath);
	}
	pFile->uCheck = uCheck;
	pFile->uLength = uLength;
}

void TextFile::Forget(const char *sPath)
{
	MutexGuard Guard(&gKnownLock);
	::List<KnownFile> *pKnown = Known();
	for(uint uFile = pKnown->Count(); uFile > 0; uFile--)
	{
		if((*pKnown)[uFile - 1].Path.IsSameName(sPath))
		{
			pKnown->Remove(uFile - 1);
		}
	}
}

bool TextFile::IsOther(const char *sPath, const char *pText, uint uLength)
{
	const uint uCheck = Crc32(0, (const byte *)pText, uLength);
	MutexGuard Guard(&gKnownLock);
	const KnownFile *pFile = FindKnown(sPath);
	return pFile && (pFile->uCheck != uCheck || pFile->uLength != uLength);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
