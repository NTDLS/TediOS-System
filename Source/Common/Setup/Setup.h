////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SETUP_SETUP_H_
#define _SETUP_SETUP_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Setups: compiling a script into {Name}-Setup.bxe, installing it, and removing what was installed, see
        Documentation/Libraries/Setup.md.

    A setup file is the application Apps\SetupStub with a zip file after it. The zip file has the files of the application, with their paths
        in its directory, "$setup.yaml", which has the rest of the script, and "$license.txt" when there is a license.

    What is installed goes to Apps\{Name} of the disk that TightOS started from. Each thing that the setup does is written to
        Apps\{Name}\Uninstall.yaml, which is what removing it undoes. Apps\Explore\InstallLog.yaml lists the installed applications.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Types.H"
#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SETUP_WHY_SIZE			1024	//Room for why something did not work.
#define SETUP_TEXT_SIZE			128		//For a name, version or publisher.
#define SETUP_MANIFEST			"$setup.yaml"
#define SETUP_LICENSE			"$license.txt"	//In the setup file only, it is not installed.
#define SETUP_LICENSE_MAX		(256 * 1024)
#define SETUP_UNINSTALL_FILE	"Uninstall.yaml"
#define SETUP_STUB				"SetupStub"

//uDone of uTotal files, sName is the one that is next. False stops it.
typedef bool (*SETUPPROGRESS)(void *pUser, const char *sName, uint uDone, uint uTotal);
//Whether sPath, a file of "replace: ask" that is there already, may be replaced. sVersion is that of the file, "" if it has none.
typedef bool (*SETUPASK)(void *pUser, const char *sPath, const char *sVersion);
//A line about what the compiler does.
typedef void (*SETUPMESSAGE)(void *pUser, const char *sText);

typedef struct _tag_Setup_Info {
	char sName[SETUP_TEXT_SIZE];
	char sVersion[SETUP_TEXT_SIZE];
	char sPublisher[SETUP_TEXT_SIZE];
	char sWebsite[APPLICATION_MAX_PATH];
} SETUPINFO;

//An installed application, from InstallLog.yaml.
typedef struct _tag_Setup_Installed {
	SETUPINFO Info;
	char sUninstall[APPLICATION_MAX_PATH];
} SETUPINSTALLED;

namespace Setup {
	//Compiles the script into sOutput, or with "" into {Name}-Setup.bxe next to it, which sOutput then gets (room for APPLICATION_MAX_PATH).
	//	sStub is the application in front, NULL for the one that comes with TightOS. All paths must be complete.
	bool Compile(const char *sScript, const char *sStub, char *sOutput, SETUPMESSAGE Message, void *pUser, char *sWhy);

	//Installed applications, by the order in InstallLog.yaml. *ppOut is for free(). False if the list can not be read.
	bool ListInstalled(SETUPINSTALLED **ppOut, uint *pCount, char *sWhy);

	//Removes an application that a setup installed. With bData also what it made in its directory, and the files that were kept.
	bool Remove(const char *sName, bool bData, SETUPPROGRESS Progress, void *pUser, char *sWhy);

	//Apps\{Name} of the disk that TightOS started from. sOut must have room for APPLICATION_MAX_PATH.
	void DirectoryOf(const char *sName, char *sOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

class ZipReader;
class DataDocument;
class SetupActions;

//A setup file that is opened, to install it.
class SetupPackage {
public:
	SetupPackage(void);
	~SetupPackage(void);

	bool Open(const char *sPath, char *sWhy);
	const SETUPINFO *Info(void) { return &this->About; }
	const char *RunAfter(void) { return this->sRunAfter; }		//Complete path of what can be started at the end, "" for nothing.
	const char *Readme(void) { return this->sReadme; }			//Complete path of the installed readme, "" for none.
	const char *License(void) { return this->sLicense; }		//The text to agree to, NULL for none.
	uint LicenseLength(void) { return this->uLicense; }
	bool HasOptionalShortcuts(void) { return this->bOptional; }	//Shortcuts that the user can leave out.
	const char *Installed(void) { return this->sInstalled; }	//The version that is there already, "" if it is not installed.

	//Asks about each file of "replace: ask" that is there already. Call it before Install(), which does not replace one without a yes.
	void AskAbout(SETUPASK Ask, void *pUser);

	//With bOptional also the shortcuts that can be left out. A new installation that fails is undone.
	bool Install(bool bOptional, SETUPPROGRESS Progress, void *pUser, char *sWhy);

private:
	SetupPackage(const SetupPackage &);
	SetupPackage &operator=(const SetupPackage &);

	ZipReader *pZip;
	DataDocument *pManifest;
	SETUPINFO About;
	char sRunAfter[APPLICATION_MAX_PATH];
	char sReadme[APPLICATION_MAX_PATH];
	char *sLicense;
	uint uLicense;
	char sInstalled[SETUP_TEXT_SIZE];
	bool bOptional;
	SetupActions *pReplace;		//The files that AskAbout() got a yes for.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
