////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILETOOLS_DISKPROPERTIESFORM_CPP_
#define _FILETOOLS_DISKPROPERTIESFORM_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The form with the properties of a disk, see DiskPropertiesForm.h.

    The thread and the form share a DISKFACTS on the heap. The one that is done with it last frees it, so that the form can close at once.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../STDLib.H"
#include "../String.H"
#include "../sprintf.H"
#include "../SFSFormat.H"
#include "../DiskTools/BlockMap.h"
#include "../DiskTools/PhysicalDisks.h"

#include "DiskPropertiesForm.h"
#include "FilePaths.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define PIE_SAMPLES			4		//In each direction, for smooth edges.
#define PIE_PI				3.14159265f

struct DISKFACTS {
	volatile uint uUsers;		//The form and the thread.
	char sRoot[4];
	bool bHasMap;				//It has a block map: a hard disk with the file system of TightOS.

	SUPERBLOCK Super;			//When bSuper is true.
	volatile bool bSuper;
	volatile uint uChecked;		//Blocks.
	volatile uint uFree;
	volatile uint uBad;
	volatile uint uReserved;
	volatile uint uLongestFree;	//Free blocks next to each other.
	volatile uint uBreaks;		//Blocks of a file that are not followed by the next one of it.
	volatile uint uLinks;
	volatile bool bMapDone;

	FILECOUNT Count;
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The thread:

static void ReleaseFacts(DISKFACTS *pFacts)
{
	if(AtomicAdd(&pFacts->uUsers, (uint)-1) == 1)
	{
		free(pFacts);
	}
}

static void ReadMap(DISKFACTS *pFacts)
{
	byte *pBlock = (byte *)malloc(SFS_MAX_BLOCK_SIZE);
	if(!pBlock)
	{
		return;
	}
	const bool bRead = FileSystem::ReadBlocks(pFacts->sRoot, 0, 1, pBlock);
	memcpy(&pFacts->Super, pBlock, sizeof(SUPERBLOCK));
	free(pBlock);
	if(!bRead || strncmp(pFacts->Super.sSignature, SFS_SIGNATURE, sizeof(pFacts->Super.sSignature)) != 0
		|| pFacts->Super.uChecksum != SuperBlockChecksum(&pFacts->Super))
	{
		return;
	}
	pFacts->bSuper = true;

	BlockMap *pMap = new BlockMap();
	const uint uTotal = pFacts->Super.uTotalBlocks;
	if(pMap->Open(pFacts->sRoot, &pFacts->Super))
	{
		uint uRun = 0;
		for(uint uBlock = 0; uBlock < uTotal && !pMap->Failed(); uBlock++)
		{
			if((uBlock & 0xFFFF) == 0)
			{
				pFacts->uChecked = uBlock;
				if(pFacts->Count.uStop)
				{
					break;
				}
			}
			const uint uValue = pMap->Get(uBlock);
			if(uValue == SFSMAP_FREE)
			{
				pFacts->uFree++;
				uRun++;
				pFacts->uLongestFree = (uRun > pFacts->uLongestFree) ? uRun : pFacts->uLongestFree;
				continue;
			}
			uRun = 0;
			if(uValue == SFSMAP_BAD)
			{
				pFacts->uBad++;
			}
			else if(uValue == SFSMAP_RESERVED)
			{
				pFacts->uReserved++;
			}
			else if(uValue != SFSMAP_END)
			{
				pFacts->uLinks++;
				pFacts->uBreaks += (uValue != uBlock + 1) ? 1 : 0;
			}
		}
		pFacts->bMapDone = !pFacts->Count.uStop && !pMap->Failed();
	}
	delete pMap;
}

static int FactsThread(void *pArgument)
{
	DISKFACTS *pFacts = (DISKFACTS *)pArgument;
	CountFiles(pFacts->sRoot, &pFacts->Count);
	if(pFacts->bHasMap && !pFacts->Count.uStop)
	{
		ReadMap(pFacts);
	}
	ReleaseFacts(pFacts);
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The chart:

static uint Percent(ui64 uPart, ui64 uAll)
{
	return uAll ? (uint)((uPart * 100 + uAll / 2) / uAll) : 0;
}

UsageChart::UsageChart(void)
{
	this->uUsed = 0;
	this->uCapacity = 0;
}

void UsageChart::SetUsage(ui64 uNewUsed, ui64 uNewCapacity)
{
	if(uNewUsed != this->uUsed || uNewCapacity != this->uCapacity)
	{
		this->uUsed = uNewUsed;
		this->uCapacity = uNewCapacity;
		this->Invalidate();
	}
}

//From 0 to 2 pi, by the formula of Bhaskara: right to two thousandths, much less than a pixel here.
static float Sine(float fAngle)
{
	if(fAngle > PIE_PI)
	{
		return -Sine(fAngle - PIE_PI);
	}
	const float fPart = fAngle * (PIE_PI - fAngle);
	return 16.0f * fPart / (5.0f * PIE_PI * PIE_PI - 4.0f * fPart);
}

//Clockwise from the top. Is this point, from the center, in the part up to the angle?
static bool InSlice(float fX, float fY, float fSine, float fCosine, bool bLarge)
{
	const bool bRight = fX >= 0.0f;							//Less than half a circle after the top.
	const bool bBefore = fSine * fY + fCosine * fX <= 0.0f;	//Less than half a circle before the end.
	return bLarge ? (bRight || bBefore) : (bRight && bBefore);
}

void UsageChart::PaintLegend(Painter *pPainter, int iY, uint uColor, const char *sName, ui64 uBytes)
{
	char sText[64];
	char sSize[24];
	const int iX = this->iHeight + 24;
	const int iBox = 12;
	pPainter->FillRect(iX, iY + (Painter::LineHeight() - iBox) / 2, iBox, iBox, uColor);
	pPainter->DrawText(iX + 20, iY, sName, COLOR_TEXT);
	FileSizeText(sSize, sizeof(sSize), uBytes);
	snprintf(sText, sizeof(sText), "%s, %u%%", sSize, Percent(uBytes, this->uCapacity));
	pPainter->DrawText(iX + 90, iY, sText, COLOR_TEXT);
}

void UsageChart::OnPaint(Painter *pPainter)
{
	Control::OnPaint(pPainter);
	const uint uUsedColor = COLOR_SELECT;
	const uint uFreeColor = COLOR_SELECT_DIM;
	const float fShare = this->uCapacity ? (float)(this->uUsed / 1024) / (float)(this->uCapacity / 1024 + 1) : 0.0f;
	const float fAngle = ((fShare > 1.0f) ? 1.0f : fShare) * 2.0f * PIE_PI;
	const float fSine = Sine(fAngle);
	const float fCosine = Sine((fAngle < 1.5f * PIE_PI) ? fAngle + 0.5f * PIE_PI : fAngle - 1.5f * PIE_PI);
	const int iSize = this->iHeight - 8;
	const float fRadius = iSize / 2.0f;
	for(int iY = 0; iY < iSize; iY++)
	{
		for(int iX = 0; iX < iSize; iX++)
		{
			int iIn = 0;
			int iUsed = 0;
			for(int iSample = 0; iSample < PIE_SAMPLES * PIE_SAMPLES; iSample++)
			{
				const float fX = iX + ((iSample % PIE_SAMPLES) + 0.5f) / PIE_SAMPLES - fRadius;
				const float fY = iY + ((iSample / PIE_SAMPLES) + 0.5f) / PIE_SAMPLES - fRadius;
				if(fX * fX + fY * fY <= fRadius * fRadius)
				{
					iIn++;
					iUsed += InSlice(fX, fY, fSine, fCosine, fAngle > PIE_PI) ? 1 : 0;
				}
			}
			if(iIn)
			{
				pPainter->BlendPixel(iX + 4, iY + 4, uFreeColor, iIn * 255 / (PIE_SAMPLES * PIE_SAMPLES));
				pPainter->BlendPixel(iX + 4, iY + 4, uUsedColor, iUsed * 255 / (PIE_SAMPLES * PIE_SAMPLES));
			}
		}
	}

	char sText[64];
	char sSize[24];
	const int iLine = Painter::LineHeight() + 8;
	const int iTop = (this->iHeight - 3 * iLine) / 2 + 4;
	this->PaintLegend(pPainter, iTop, uUsedColor, "Used", this->uUsed);
	this->PaintLegend(pPainter, iTop + iLine, uFreeColor, "Free", this->uCapacity - this->uUsed);
	FileSizeText(sSize, sizeof(sSize), this->uCapacity);
	snprintf(sText, sizeof(sText), "%s", sSize);
	pPainter->DrawText(this->iHeight + 44, iTop + 2 * iLine, "Capacity", COLOR_TEXT);
	pPainter->DrawText(this->iHeight + 114, iTop + 2 * iLine, sText, COLOR_TEXT);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The form:

static const char *TypeOf(const SYSDISKINFO *pDisk)
{
	switch(pDisk->uType)
	{
		case DISKTYPE_HARD: return "Disk";
		case DISKTYPE_CD: return "CD";
		case DISKTYPE_BOOT: return "Boot disk, in memory";
		case DISKTYPE_SERVED: return "Drive of another system";
	}
	return "Unknown";
}

DiskPropertiesForm::DiskPropertiesForm(const SYSDISKINFO *pInfo)
{
	char sText[80];
	this->Disk = *pInfo;
	this->pFacts = NULL;
	snprintf(sText, sizeof(sText), "Properties of disk %c:", pInfo->cLetter);
	this->SetText(sText);

	//A disk with an unknown size has no chart.
	this->Usage.SetUsage(pInfo->uCapacity - pInfo->uFree, pInfo->uCapacity);
	if(!pInfo->uCapacity)
	{
		const int iChart = this->Usage.Height();
		this->Usage.SetVisible(false);
		this->Facts.SetLocation(this->Facts.Left(), this->Facts.Top() - iChart);
		this->CloseButton.SetLocation(this->CloseButton.Left(), this->CloseButton.Top() - iChart);
		this->SetClientSize(this->ClientRect().iWidth, this->ClientRect().iHeight - iChart);
	}

	this->Facts.Set("Type", TypeOf(pInfo));
	if(pInfo->sName[0])
	{
		this->Facts.Set("Name", pInfo->sName);
	}
	if(pInfo->uCapacity)
	{
		this->Facts.SetBytes("Capacity", pInfo->uCapacity);
		this->Facts.SetBytes("Used", pInfo->uCapacity - pInfo->uFree);
		this->Facts.SetBytes("Free", pInfo->uFree);
	}
	this->Facts.Set("Can be changed", pInfo->bReadOnly ? "No, read-only" : "Yes");
	this->Facts.Set("System drive", (FileSystem::GetBootDisk() == pInfo->cLetter) ? "Yes" : "No");
	this->AddDrive();

	//Not a drive of another system: reading all of its directories can take very long there.
	if(pInfo->uType != DISKTYPE_SERVED)
	{
		this->pFacts = (DISKFACTS *)calloc(1, sizeof(DISKFACTS));
	}
	if(this->pFacts)
	{
		uint uId;
		this->pFacts->uUsers = 2;
		this->pFacts->bHasMap = pInfo->uType == DISKTYPE_HARD;
		snprintf(this->pFacts->sRoot, sizeof(this->pFacts->sRoot), "%c:\\", pInfo->cLetter);
		this->Update();
		if(CreateThread(FactsThread, this->pFacts, &uId))
		{
			this->Clock.Start();
		}
		else{
			this->pFacts->uUsers = 1;
		}
	}
}

DiskPropertiesForm::~DiskPropertiesForm(void)
{
	this->Clock.Stop();
	if(this->pFacts)
	{
		(void)AtomicSwap(&this->pFacts->Count.uStop, 1);
		ReleaseFacts(this->pFacts);
	}
}

void DiskPropertiesForm::Show(Form *pOwner, char cLetter)
{
	SYSDISKINFO Info;
	const char sRoot[4] = { cLetter, ':', '\\', '\0' };
	if(!FilePaths::GetDisk(sRoot, &Info))
	{
		MessageBox::Show(pOwner, "This disk is not there any more.", "Properties", MB_OK, ICON_ERROR);
		return;
	}
	DiskPropertiesForm *pForm = new DiskPropertiesForm(&Info);
	(void)pForm->ShowDialog(pOwner);
	delete pForm;
}

void DiskPropertiesForm::AddDrive(void)
{
	if(this->Disk.uType != DISKTYPE_HARD)
	{
		return;
	}
	char sText[80];
	PHYSICALDISK *pDisks = (PHYSICALDISK *)calloc(PHYSICALDISK_MAX, sizeof(PHYSICALDISK));
	const uint uCount = pDisks ? PhysicalDisks::List(pDisks, PHYSICALDISK_MAX) : 0;
	for(uint uDisk = 0; uDisk < uCount && uDisk < PHYSICALDISK_MAX; uDisk++)
	{
		const PHYSICALDISK *pDrive = &pDisks[uDisk];
		if(pDrive->cLetter != this->Disk.cLetter)
		{
			continue;
		}
		snprintf(sText, sizeof(sText), "%s", pDrive->Info.sModel);
		Trim(sText);
		this->Facts.Set("Drive", sText[0] ? sText : "Unknown");
		snprintf(sText, sizeof(sText), "%s", pDrive->Info.sSerialNumber);
		Trim(sText);
		if(sText[0])
		{
			this->Facts.Set("Serial number", sText);
		}
		snprintf(sText, sizeof(sText), "%s", pDrive->Info.sFirmwareRev);
		Trim(sText);
		if(sText[0])
		{
			this->Facts.Set("Firmware", sText);
		}
		this->Facts.SetBytes("Size of the drive", pDrive->Info.uCapacity);
		snprintf(sText, sizeof(sText), " of %u bytes", pDrive->Info.uBytesPerSector);
		this->Facts.SetCount("Sectors", pDrive->Info.uSectors, sText);
		if(pDrive->uChannel == SFS_BIOS_CHANNEL)
		{
			this->Facts.Set("Connected to", "The BIOS");
		}
		else{
			snprintf(sText, sizeof(sText), "Channel %u, disk %u", pDrive->uChannel, pDrive->uDisk);
			this->Facts.Set("Connected to", sText);
		}
	}
	free(pDisks);

	SYSIOCACHEINFO Cache;
	FileSystem::GetCache(&Cache);
	const bool bCached = Cache.Settings.bEnabled && IndexOf(Cache.Settings.sExclude, this->Disk.cLetter) < 0;
	this->Facts.Set("Write cache", bCached ? "On" : "Off");
}

void DiskPropertiesForm::Update(void)
{
	DISKFACTS *pNow = this->pFacts;
	const char *sMore = pNow->Count.bDone ? "" : ", counting...";
	char sText[APPLICATION_MAX_PATH + 48];
	this->Facts.SetCount("Files", pNow->Count.uFiles, sMore);
	this->Facts.SetCount("Directories", pNow->Count.uDirectories, sMore);
	this->Facts.SetBytes("Size of all files", pNow->Count.uBytes);
	{
		MutexGuard Guard(&pNow->Count.Lock);
		if(pNow->Count.sLargest[0])
		{
			char sSize[24];
			FileSizeText(sSize, sizeof(sSize), pNow->Count.uLargest);
			snprintf(sText, sizeof(sText), "%s, %s", sSize, pNow->Count.sLargest);
			this->Facts.Set("Largest file", sText);
		}
	}
	if(!pNow->bSuper)
	{
		return;
	}
	const SUPERBLOCK *pSuper = &pNow->Super;
	const uint uBlockSize = pSuper->uBlockSize;
	snprintf(sText, sizeof(sText), "Simple File System, version %u", (uint)pSuper->uVersion);
	this->Facts.Set("File system", sText);
	snprintf(sText, sizeof(sText), "%08X", pSuper->uUID);
	this->Facts.Set("Device number", sText);
	this->Facts.SetBytes("Size of a block", uBlockSize);
	this->Facts.SetCount("Blocks", pSuper->uTotalBlocks);
	this->Facts.SetBytes("Block map", (ui64)pSuper->uMapBlocks * uBlockSize);
	if(!pNow->bMapDone)
	{
		snprintf(sText, sizeof(sText), "Reading the block map, %u%%...", Percent(pNow->uChecked, pSuper->uTotalBlocks));
		this->Facts.Set("Free blocks", sText);
		return;
	}
	this->Facts.SetCount("Free blocks", pNow->uFree);
	this->Facts.SetCount("Used blocks", pSuper->uTotalBlocks - pNow->uFree - pNow->uReserved - pNow->uBad);
	this->Facts.SetCount("Reserved blocks", pNow->uReserved);
	this->Facts.SetCount("Bad blocks", pNow->uBad);
	this->Facts.SetBytes("Largest free piece", (ui64)pNow->uLongestFree * uBlockSize);
	const uint uTenths = pNow->uLinks ? (uint)((ui64)pNow->uBreaks * 1000 / pNow->uLinks) : 0;
	snprintf(sText, sizeof(sText), "%u.%u%%, files continue in another place %u times", uTenths / 10, uTenths % 10, pNow->uBreaks);
	this->Facts.Set("Fragmentation", sText);
}

void DiskPropertiesForm::OnTimer(Component *pSender)
{
	SYSDISKINFO Info;
	const char sRoot[4] = { this->Disk.cLetter, ':', '\\', '\0' };
	if(FilePaths::GetDisk(sRoot, &Info) && Info.uCapacity)
	{
		this->Usage.SetUsage(Info.uCapacity - Info.uFree, Info.uCapacity);
		this->Facts.SetBytes("Used", Info.uCapacity - Info.uFree);
		this->Facts.SetBytes("Free", Info.uFree);
	}
	this->Update();
}

void DiskPropertiesForm::OnClose(Component *pSender)
{
	this->Close();
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void DiskPropertiesForm::ReservedDiskPropertiesForm1(void) {}
void DiskPropertiesForm::ReservedDiskPropertiesForm2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Spare virtual functions, so that applications that derive from these classes keep running when one is added.
void UsageChart::ReservedUsageChart1(void) {}
void UsageChart::ReservedUsageChart2(void) {}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
