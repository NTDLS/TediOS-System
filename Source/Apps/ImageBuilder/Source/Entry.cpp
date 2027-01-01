////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ENTRY_CPP_
#define _ENTRY_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Creates the bootable images of TightOS, for Images\Build.bat of TightOS-Build: a CD (see CdImage.h) or a USB stick (see UsbImage.h). Both start on PCs with a BIOS and with
        UEFI (see FatImage.h). The same files always give exactly the same image. Also creates empty disks for Bochs (see BochsDisk.h).
    It is built for TightOS and, with Tools\WindowsApi of TightOS-Build, for Windows.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Common/STDLib.H"
#include "Common/String.H"
#include "Common/sprintf.H"

#include "Common/BuildTools/Files.h"
#include "BochsDisk.h"
#include "CdImage.h"
#include "FatImage.h"
#include "UsbImage.h"

static const char HelpText[] =
	"ImageBuilder: creates the bootable images of TightOS, and disks for Bochs.\n"
	"\n"
	"Usage:\n"
	"  ImageBuilder cd <image> <directory...> [--over <directory...>]\n"
	"  ImageBuilder usb <image> <size in MB> <directory...> [--over <directory...>]\n"
	"  ImageBuilder efi <file> <loader>\n"
	"  ImageBuilder bochs <image> <cylinders> <heads> <sectors>\n"
	"\n"
	"For cd and usb, the contents of the directories are combined into the root of the image, without two of the same file. Only those\n"
	"after --over replace files of the others: that is how the Debug build is put over that of Release. They must have the kernel, the shell, its library and\n"
	"the boot loaders, see Images\\Build.bat of TightOS-Build.\n"
	"efi makes the partition for UEFI from bootx64.efi. Install also writes it to a disk.\n"
	"A disk for Bochs is empty and not formatted. It never replaces one that is there.\n"
	"\n"
	"Exit codes: 0 done, 1 failed.\n";

static char sImagePath[APPLICATION_MAX_PATH];	//For OnFailure().

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void OnFailure(const char *sReason)
{
	printf("Failed to create %s: %s\n", sImagePath, sReason);
}

static void CreateEfi(const String &Output, const String &LoaderPath)
{
	uint uLoaderBytes, uBytes;
	byte *pLoader = Files::ReadAll(LoaderPath, &uLoaderBytes);
	const byte *pImage = FatImage::CreateForDisk(pLoader, uLoaderBytes, &uBytes);
	ImageWriter Writer(Output);
	Writer.WriteAt(0, pImage, uBytes);
	Writer.Finish(uBytes);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" int ApplicationMain(void)
{
	SetFailureHandler(OnFailure);
	const char *sArguments = GetArguments();
	char sWord[APPLICATION_MAX_PATH];
	List<String> Words;
	while(NextArgument(&sArguments, sWord, sizeof(sWord)))
	{
		Words.Add(sWord);
	}
	const bool bCd = Words.Count() >= 3 && Words[0].Is("cd");
	const bool bUsb = Words.Count() >= 4 && Words[0].Is("usb") && atoi(Words[2].Text()) > 0;
	const bool bEfi = Words.Count() == 3 && Words[0].Is("efi");
	const bool bBochs = Words.Count() == 5 && Words[0].Is("bochs") && atoi(Words[2].Text()) > 0 && atoi(Words[3].Text()) > 0 && atoi(Words[4].Text()) > 0;
	if(!bCd && !bUsb && !bEfi && !bBochs)
	{
		printf("%s", HelpText);
		return 1;
	}

	const String Output = Files::Full(Words[1].Text());
	strcpy(sImagePath, Output.Text());
	if(bEfi)
	{
		CreateEfi(Output, Files::Full(Words[2].Text()));
		return 0;
	}
	if(bBochs)
	{
		BochsDisk::Create(Output, (uint)atoi(Words[2].Text()), (uint)atoi(Words[3].Text()), (uint)atoi(Words[4].Text()));
		return 0;
	}
	List<String> Sources, Over;
	bool bOver = false;
	for(uint uWord = bCd ? 2 : 3; uWord < Words.Count(); uWord++)
	{
		if(Words[uWord].Is("--over"))
		{
			bOver = true;
			continue;
		}
		List<String> &Part = bOver ? Over : Sources;
		Part.Add(Files::Full(Words[uWord].Text()));
	}
	if(bCd)
	{
		CdImage::Create(Output, Sources, Over);
	}
	else{
		UsbImage::Create(Output, (uint)atoi(Words[2].Text()), Sources, Over);
	}
	return 0;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
