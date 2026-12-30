////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_PROPERTYLIST_CPP_
#define _FILETOOLS_PROPERTYLIST_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The functions of PropertyList.h.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"

#include "PropertyList.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NAME_WIDTH			150
#define FILES_PER_READ		16

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

PropertyList::PropertyList(void)
{
	(void)this->AddColumn("Property", NAME_WIDTH);
	(void)this->AddColumn("Value", 0);
}

void PropertyList::Set(const char *sName, const char *sValue)
{
	int iRow = 0;
	while(iRow < this->RowCount() && strcmp(this->Cell(iRow, 0), sName) != 0)
	{
		iRow++;
	}
	if(iRow >= this->RowCount())
	{
		this->SetRowCount(iRow + 1);
		this->SetCell(iRow, 0, sName);
	}
	this->SetCell(iRow, 1, sValue);
}

//"1,234,567"
void CountText(char *sOut, uint uSize, ui64 uCount)
{
	char sDigits[32];
	uint uAt = sizeof(sDigits) - 1;
	sDigits[uAt] = '\0';
	uint uDigits = 0;
	do
	{
		if(uDigits && uDigits % 3 == 0)
		{
			sDigits[--uAt] = ',';
		}
		sDigits[--uAt] = (char)('0' + uCount % 10);
		uCount /= 10;
		uDigits++;
	}while(uCount);
	snprintf(sOut, uSize, "%s", sDigits + uAt);
}

void PropertyList::SetCount(const char *sName, ui64 uCount, const char *sEnd)
{
	char sNumber[32];
	char sText[96];
	CountText(sNumber, sizeof(sNumber), uCount);
	snprintf(sText, sizeof(sText), "%s%s", sNumber, sEnd);
	this->Set(sName, sText);
}

void PropertyList::SetBytes(const char *sName, ui64 uBytes)
{
	char sSize[24];
	char sNumber[32];
	char sText[80];
	FileSizeText(sSize, sizeof(sSize), uBytes);
	this->Set(sName, sSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//Without a function that calls itself: the ones to read are in a list.
void CountFiles(const char *sStart, FILECOUNT *pCount)
{
	SYSFILEINFO *pFiles = (SYSFILEINFO *)malloc(FILES_PER_READ * sizeof(SYSFILEINFO));
	char **sTodo = NULL;
	uint uTodo = 0;
	uint uSpace = 0;
	char *sDirectory = DuplicateText(sStart);
	while(pFiles && sDirectory && !pCount->uStop)
	{
		uint uPosition = 0;
		uint uCount;
		while(!pCount->uStop && (uCount = FileSystem::ReadDirectory(sDirectory, &uPosition, pFiles, FILES_PER_READ)) != 0 && uCount != FILE_ERROR)
		{
			for(uint uFile = 0; uFile < uCount; uFile++)
			{
				const SYSFILEINFO *pInfo = &pFiles[uFile];
				char sPath[APPLICATION_MAX_PATH];
				FilePaths::Join(sPath, sDirectory, pInfo->sName);
				if(pInfo->uAttributes & FILEATTRIB_DIRECTORY)
				{
					pCount->uDirectories++;
					if(uTodo >= uSpace)
					{
						char **sNew = (char **)realloc(sTodo, (uSpace + 64) * sizeof(char *));
						if(!sNew)
						{
							continue;
						}
						sTodo = sNew;
						uSpace += 64;
					}
					char *sCopy = DuplicateText(sPath);
					if(sCopy)
					{
						sTodo[uTodo++] = sCopy;
					}
					continue;
				}
				pCount->uFiles++;
				pCount->uBytes += pInfo->uSize;
				if(pInfo->uSize > pCount->uLargest)
				{
					MutexGuard Guard(&pCount->Lock);
					strcpy(pCount->sLargest, sPath);
					pCount->uLargest = pInfo->uSize;
				}
			}
		}
		free(sDirectory);
		sDirectory = uTodo ? sTodo[--uTodo] : NULL;
	}
	free(sDirectory);
	while(uTodo)
	{
		free(sTodo[--uTodo]);
	}
	free(sTodo);
	free(pFiles);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void PropertyList::ReservedPropertyList1(void) {}
void PropertyList::ReservedPropertyList2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
