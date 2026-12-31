////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_FILEVERSION_H_
#define _API_FILEVERSION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileVersion: the version of an application, library or driver, from "version" in its Resources.yaml:

            FILEVERSION Version;
            if(FileVersion::Read("C:\\System\\Libraries\\FORMS.BXL", &Version)) ...

    In the file it is the section FILEVERSION_SECTION, which is not loaded into memory: the number, name, publisher, description and url, each with a 0
        after it. It says which copy of a file is newer, not what it works with: see Documentation\\Kernel\\Compatibility.md for that.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../Types.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define FILEVERSION_SECTION		".tightos.version"
#define FILEVERSION_NUMBER_SIZE	32
#define FILEVERSION_TEXT_SIZE	128
#define FILEVERSION_LONG_SIZE	256

typedef struct _tag_File_Version {
	char sNumber[FILEVERSION_NUMBER_SIZE];			//Major.Minor.Patch.
	char sName[FILEVERSION_TEXT_SIZE];
	char sPublisher[FILEVERSION_TEXT_SIZE];
	char sDescription[FILEVERSION_LONG_SIZE];
	char sUrl[FILEVERSION_LONG_SIZE];				//Where to read more, "" for none.
} FILEVERSION;

namespace FileVersion {
	//What the application, library or driver sPath says about itself, without starting or loading it. False if the file can not be read or has no
	//	version. A text that is longer than its room is cut off.
	bool Read(const char *sPath, FILEVERSION *pOut);

	//Negative if sLeft is the older number, positive if it is the newer one, 0 if they are the same. Each part is compared as a number, so 1.10.0 is
	//	newer than 1.9.0. A part that is missing is 0.
	int Compare(const char *sLeft, const char *sRight);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
