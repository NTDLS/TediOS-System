////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _ABIGUARD_H_
#define _ABIGUARD_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Stops a change that would break applications which are already built, see Documentation/Kernel/Compatibility.md.

    For each library of TightOS, Source/Abi has a record of what applications are built against: the functions that it exports, the sizes of its
        public classes and structures, where their members and virtual functions are, and the values of its constants. The build reads the same from
        the library that it has just linked, and compares:
    - Something of the record is gone or different: only a new Major version may do that.
    - Something is new: it needs a new Minor version.
    With the right version in Version.h, the record is written again. It is committed with the change.

    It reads the debug information with readelf, so it only runs where that is: on Windows, not in TightOS.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Library.h"
#include "Toolchain.h"

//One library to check.
typedef struct _tag_Abi_Library {
	const Library *pLibrary;
	String Output;			//The linked library.
} ABILIBRARY;

//Ends the build when one of them was changed in a way that its version does not allow. Libraries of other repositories are not checked: their name
//	changes with their headers, see Library::Interface.
void CheckAbi(const String &CommonDirectory, const String &ObjectsDirectory, const Toolchain &Tools, const List<ABILIBRARY> &Libraries, uint uMajor,
	uint uMinor);

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
