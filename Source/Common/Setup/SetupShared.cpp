////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUP_SETUPSHARED_CPP_
#define _SETUP_SETUPSHARED_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What compiling needs of SetupFiles.h, apart from installing and removing: package for Windows is built with this and not with those, see
        BuildTools.bat of TightOS-Build.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "SetupFiles.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

SetupActions::SetupActions(void)
{
	this->pActions = NULL;
	this->uCount = 0;
	this->uSpace = 0;
}

SetupActions::~SetupActions(void)
{
	for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
	{
		free(this->pActions[uIndex].sPath);
	}
	free(this->pActions);
}

int SetupActions::Find(const char *sPath, uint uKind) const
{
	for(uint uIndex = 0; uIndex < this->uCount; uIndex++)
	{
		const uint uOther = this->pActions[uIndex].uKind;
		if((uOther == uKind || (uOther <= SETUP_DIRECTORY && uKind <= SETUP_DIRECTORY)) && strcmpi(this->pActions[uIndex].sPath, sPath) == 0)
		{
			return (int)uIndex;
		}
	}
	return -1;
}

bool SetupActions::Add(uint uKind, const char *sPath)
{
	if(this->Find(sPath, uKind) >= 0)
	{
		return true;
	}
	if(this->uCount == this->uSpace)
	{
		const uint uNewSpace = this->uSpace ? this->uSpace * 2 : 32;
		SETUPACTION *pNew = (SETUPACTION *)realloc(this->pActions, uNewSpace * sizeof(SETUPACTION));
		if(!pNew)
		{
			return false;
		}
		this->pActions = pNew;
		this->uSpace = uNewSpace;
	}
	char *sCopy = (char *)malloc(strlen(sPath) + 1);
	if(!sCopy)
	{
		return false;
	}
	strcpy(sCopy, sPath);
	this->pActions[this->uCount].uKind = uKind;
	this->pActions[this->uCount++].sPath = sCopy;
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool SetupFiles::ValidName(const char *sName)
{
	const uint uLength = sName ? strlen(sName) : 0;
	if(!uLength || uLength > 64 || sName[0] == '.' || sName[0] == ' ' || sName[uLength - 1] == ' ' || sName[uLength - 1] == '.')
	{
		return false;
	}
	for(uint uChar = 0; uChar < uLength; uChar++)
	{
		const char c = sName[uChar];
		if((uchar)c < ' ' || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
		{
			return false;
		}
	}
	return true;
}

bool SetupFiles::ValidTarget(const char *sPath)
{
	if(!sPath[0] || sPath[0] == '\\' || strlen(sPath) > 200)
	{
		return false;
	}
	uint uStart = 0;
	for(uint uChar = 0; ; uChar++)
	{
		const char c = sPath[uChar];
		if(c == ':' || c == '*' || c == '?' || c == '/')
		{
			return false;
		}
		if(c == '\\' || !c)
		{
			const uint uLength = uChar - uStart;
			//No empty name, "." or "..".
			if(!uLength || (sPath[uStart] == '.' && (uLength == 1 || (uLength == 2 && sPath[uStart + 1] == '.'))))
			{
				return false;
			}
			uStart = uChar + 1;
		}
		if(!c)
		{
			return true;
		}
	}
}

bool SetupFiles::ReadVersion(const char *sText, uint *puMajor, uint *puMinor)
{
	uint uPart[2] = { 0, 0 };
	uint uAt = 0;
	uint uDigits = 0;
	for(const char *pChar = sText; *pChar; pChar++)
	{
		if(*pChar >= '0' && *pChar <= '9' && uDigits < 4)
		{
			uPart[uAt] = uPart[uAt] * 10 + (*pChar - '0');
			uDigits++;
		}
		else if(*pChar == '.' && uAt == 0 && uDigits)
		{
			uAt = 1;
			uDigits = 0;
		}
		else{
			return false;
		}
	}
	*puMajor = uPart[0];
	*puMinor = uPart[1];
	return uDigits > 0;
}

bool SetupFiles::Exists(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info);
}

bool SetupFiles::IsDirectory(const char *sPath)
{
	SYSFILEINFO Info;
	return FileSystem::GetFileInfo(sPath, &Info) && (Info.uAttributes & FILEATTRIB_DIRECTORY);
}

bool SetupFiles::AddText(DataText *pOut, const char *sText)
{
	return pOut->Add(sText, strlen(sText));
}

bool SetupFiles::AddQuoted(DataText *pOut, const char *sText)
{
	bool bOk = pOut->Add('\'');
	for(const char *pChar = sText; *pChar && bOk; pChar++)
	{
		bOk = pOut->Add(*pChar) && (*pChar != '\'' || pOut->Add('\''));
	}
	return bOk && pOut->Add('\'');
}

bool SetupFiles::AddKey(DataText *pOut, const char *sKey, const char *sValue)
{
	return !sValue || !sValue[0] || (AddText(pOut, sKey) && AddQuoted(pOut, sValue) && AddText(pOut, "\r\n"));
}

bool SetupFiles::WriteText(const char *sPath, const DataText *pText)
{
	char sTemporary[APPLICATION_MAX_PATH];
	File Output;
	if(!FileSystem::MakeTemporary(sPath, sTemporary) || !Output.Open(sTemporary, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return false;
	}
	const bool bWritten = Output.Write(pText->sText, pText->uLength) == pText->uLength;
	Output.Close();
	if(!bWritten || !FileSystem::Replace(sTemporary, sPath))
	{
		FileSystem::DeleteFile(sTemporary);
		return false;
	}
	return true;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
