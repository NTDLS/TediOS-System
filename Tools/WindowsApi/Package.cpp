////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _WINDOWSAPI_PACKAGE_CPP_
#define _WINDOWSAPI_PACKAGE_CPP_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What only package needs, on top of Api.cpp. The applications that come with TightOS, and SetupStub, are those that are built in FileSystem, two
        directories up from Tools\Bin.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Source/Common/STDLib.H"
#include "../../Source/Common/String.H"
#include "../../Source/Common/sprintf.H"
#include "../../Source/Common/Application/API.h"
#include "../../Source/Common/Application/API/Preferences.h"

#include "Host.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

File::File(const char *sPath, uint uMode)
{
	this->uHandle = 0;
	(void)this->Open(sPath, uMode);
}

bool File::IsOpen(void)
{
	return this->uHandle != 0;
}

static bool FindInFileSystem(const char *sName, char *sOut)
{
	static const char *const sPlaces[] = { "Apps", "Services" };
	const int iEnd = (int)strlen(sName) - 4;
	const int iLength = (iEnd > 0 && strcmpi(sName + iEnd, ".bxe") == 0) ? iEnd : (int)strlen(sName);
	if(!iLength || IndexOf(sName, '\\') >= 0 || IndexOf(sName, '/') >= 0 || IndexOf(sName, ':') >= 0)
	{
		return false;
	}
	char sRoot[APPLICATION_MAX_PATH];
	snprintf(sRoot, sizeof(sRoot), "%s", HostModulePath());
	for(uint uUp = 0; uUp < 3; uUp++)		//The name, Bin and Tools.
	{
		const int iSlash = LastIndexOf(sRoot, '\\');
		if(iSlash < 0)
		{
			return false;
		}
		sRoot[iSlash] = '\0';
	}
	SYSFILEINFO Info;
	for(uint uPlace = 0; uPlace < 2; uPlace++)
	{
		snprintf(sOut, APPLICATION_MAX_PATH, "%s\\FileSystem\\%s\\%.*s\\%.*s.bxe", sRoot, sPlaces[uPlace], iLength, sName, iLength, sName);
		if(FileSystem::GetFileInfo(sOut, &Info))
		{
			return true;
		}
		snprintf(sOut, APPLICATION_MAX_PATH, "%s\\FileSystem\\%s\\%.*s.bxe", sRoot, sPlaces[uPlace], iLength, sName);
		if(FileSystem::GetFileInfo(sOut, &Info))
		{
			return true;
		}
	}
	return false;
}

bool FindSystemApplication(const char *sName, char *sOut)
{
	return FindInFileSystem(sName, sOut);
}

bool FindInstalledApplication(const char *sName, char *sOut)
{
	return FindInFileSystem(sName, sOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Zip files get the times of the files, which here stay in UTC, see Api.cpp.

Preferences::Preferences(void)
{
	memset(this, 0, sizeof(Preferences));
}

void Preferences::ToLocalTime(const SYSFILETIME *pUtc, SYSFILETIME *pLocal) const
{
	*pLocal = *pUtc;
}

void Preferences::ToUtcTime(const SYSFILETIME *pLocal, SYSFILETIME *pUtc) const
{
	*pUtc = *pLocal;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
