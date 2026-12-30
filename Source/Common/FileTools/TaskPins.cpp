////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_TASKPINS_CPP_
#define _FILETOOLS_TASKPINS_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What is pinned to the Task menu, see TaskPins.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../Text/Text.h"
#include "TaskPins.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LINE_SIZE		(2 * APPLICATION_MAX_PATH + 16)

//The directory of Explore, with "\" at its end.
static void DesktopDirectory(char *sOut)
{
	AppSettings::GetPath("Explore", TASKPINS_FILE, sOut);
	sOut[strlen(sOut) - strlen(TASKPINS_FILE)] = '\0';
}

//As YAML between single quotes, in which only the quote itself is written twice.
static uint Quoted(char *sOut, const char *sText)
{
	uint uAt = 0;
	sOut[uAt++] = '\'';
	for(; *sText && uAt + 4 < LINE_SIZE - 16; sText++)
	{
		if(*sText == '\'')
		{
			sOut[uAt++] = '\'';
		}
		sOut[uAt++] = *sText;
	}
	sOut[uAt++] = '\'';
	sOut[uAt++] = '\r';
	sOut[uAt++] = '\n';
	sOut[uAt] = '\0';
	return uAt;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

void TaskPins::Load(void)
{
	this->uCount = 0;
	char sDesktop[APPLICATION_MAX_PATH];
	char sFile[APPLICATION_MAX_PATH];
	DesktopDirectory(sDesktop);
	AppSettings::GetPath("Explore", TASKPINS_FILE, sFile);
	DataDocument Document;
	if(!Document.Load(sFile))
	{
		return;
	}
	const DataNode *pList = Document.Find("pinned");
	for(const DataNode *pItem = pList ? pList->First() : NULL; pItem && this->uCount < TASKPINS_MAX; pItem = pItem->Next())
	{
		const DataNode *pPath = pItem->Child("path");
		const DataNode *pName = pItem->Child("name");
		if(!pPath || !pPath->Text() || !pPath->Text()[0])
		{
			continue;
		}
		TaskPin *pPin = &this->Pins[this->uCount++];
		const bool bComplete = pPath->Text()[1] == ':';
		snprintf(pPin->sPath, sizeof(pPin->sPath), "%s%s", bComplete ? "" : sDesktop, pPath->Text());
		snprintf(pPin->sName, sizeof(pPin->sName), "%s", (pName && pName->Text()) ? pName->Text() : "");
	}
}

bool TaskPins::Save(void) const
{
	char sDesktop[APPLICATION_MAX_PATH];
	char sFile[APPLICATION_MAX_PATH];
	char sLine[LINE_SIZE];
	DesktopDirectory(sDesktop);
	AppSettings::GetPath("Explore", TASKPINS_FILE, sFile);
	File Output;
	if(!Output.Open(sFile, FILE_WRITE | FILE_CREATE | FILE_TRUNCATE))
	{
		return false;
	}
	strcpy(sLine, "#What is pinned to the Task menu.\r\npinned:\r\n");
	uint uLength = strlen(sLine);
	bool bWritten = Output.Write(sLine, uLength) == uLength;
	for(uint uPin = 0; uPin < this->uCount && bWritten; uPin++)
	{
		//Without the directory of Explore: it then also fits when the system is on another disk.
		const char *sPath = this->Pins[uPin].sPath;
		if(FilePaths::IsInside(sPath, sDesktop) && strlen(sPath) > strlen(sDesktop))
		{
			sPath += strlen(sDesktop);
		}
		strcpy(sLine, "  - path: ");
		uLength = strlen(sLine) + Quoted(sLine + strlen(sLine), sPath);
		bWritten = Output.Write(sLine, uLength) == uLength;
		if(bWritten && this->Pins[uPin].sName[0])
		{
			strcpy(sLine, "    name: ");
			uLength = strlen(sLine) + Quoted(sLine + strlen(sLine), this->Pins[uPin].sName);
			bWritten = Output.Write(sLine, uLength) == uLength;
		}
	}
	return bWritten;
}

int TaskPins::Find(const char *sPath) const
{
	for(uint uPin = 0; uPin < this->uCount; uPin++)
	{
		if(strcmpi(this->Pins[uPin].sPath, sPath) == 0)
		{
			return (int)uPin;
		}
	}
	return -1;
}

bool TaskPins::Add(const char *sPath)
{
	if(this->Find(sPath) >= 0)
	{
		return true;
	}
	if(this->uCount >= TASKPINS_MAX)
	{
		return false;
	}
	TaskPin *pPin = &this->Pins[this->uCount++];
	snprintf(pPin->sPath, sizeof(pPin->sPath), "%s", sPath);
	pPin->sName[0] = '\0';
	return true;
}

void TaskPins::Remove(uint uIndex)
{
	if(uIndex < this->uCount)
	{
		for(this->uCount--; uIndex < this->uCount; uIndex++)
		{
			this->Pins[uIndex] = this->Pins[uIndex + 1];
		}
	}
}

void TaskPins::Move(uint uFrom, uint uTo)
{
	if(uFrom >= this->uCount || uTo >= this->uCount || uFrom == uTo)
	{
		return;
	}
	const TaskPin Moving = this->Pins[uFrom];
	const int iStep = (uTo > uFrom) ? 1 : -1;
	for(uint uAt = uFrom; uAt != uTo; uAt += iStep)
	{
		this->Pins[uAt] = this->Pins[uAt + iStep];
	}
	this->Pins[uTo] = Moving;
}

void TaskPins::Rename(uint uIndex, const char *sName)
{
	if(uIndex < this->uCount)
	{
		snprintf(this->Pins[uIndex].sName, sizeof(this->Pins[uIndex].sName), "%s", sName);
	}
}

uint TaskPins::Signature(void) const
{
	uint uSignature = 1 + this->uCount;
	for(uint uPin = 0; uPin < this->uCount; uPin++)
	{
		for(const char *sText = this->Pins[uPin].sPath; *sText; sText++)
		{
			uSignature = uSignature * 31 + (unsigned char)*sText;
		}
		for(const char *sText = this->Pins[uPin].sName; *sText; sText++)
		{
			uSignature = uSignature * 37 + (unsigned char)*sText;
		}
		uSignature *= 41;
	}
	return uSignature;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool TaskPins::IsPinned(const char *sPath)
{
	TaskPins *pPins = new TaskPins;
	pPins->Load();
	const bool bPinned = pPins->Find(sPath) >= 0;
	delete pPins;
	return bPinned;
}

bool TaskPins::Pin(const char *sPath)
{
	TaskPins *pPins = new TaskPins;
	pPins->Load();
	const bool bPinned = pPins->Add(sPath) && pPins->Save();
	delete pPins;
	return bPinned;
}

bool TaskPins::Unpin(const char *sPath)
{
	TaskPins *pPins = new TaskPins;
	pPins->Load();
	const int iPin = pPins->Find(sPath);
	bool bSaved = true;
	if(iPin >= 0)
	{
		pPins->Remove((uint)iPin);
		bSaved = pPins->Save();
	}
	delete pPins;
	return bSaved;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
