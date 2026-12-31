////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_APPLICATIONICON_H_
#define _IMAGING_APPLICATIONICON_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ApplicationIcon: icons. The one that an application has in its own file, read without starting it, and the PNG files that a shortcut or
        Associations.yaml names. Visual Dev puts it there, from "icon" in
        Resources.yaml:

            Image Icon;
            if(ApplicationIcon::Load("C:\\Projects\\Hello\\Bin\\Hello.bxe", ICONS_SMALL, &Icon)) ...

    In the file it is the section APPLICATIONICON_SECTION, which is not loaded into memory with the application. It has one PNG file for each size,
        each after its size in bytes (a uint), and each such pair starts at a multiple of APPLICATIONICON_ALIGNMENT.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Image.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define ICONS_SMALL					16
#define ICONS_LARGE					32

#define APPLICATIONICON_SECTION		".tightos.icon"
#define APPLICATIONICON_ALIGNMENT	8

namespace ApplicationIcon {
	//iSize pixels, made smaller from the next larger one if there is none of that size. A smaller one stays as it is. False if the application has none.
	//	A PNG file is an icon itself.
	bool Load(const char *sPath, int iSize, Image *pOut);

	//The same for lists and the desktop: read again only when the file has changed. NULL if it has none. The Image is kept until the process exits:
	//	do not change or delete it.
	const Image *Get(const char *sPath, int iSize);

	//The icon that a file names, like a shortcut does: of sSmall and sLarge, which is "" for none, the one that is best for iSize. A path with a drive is
	//	complete, one that starts with "\" is on the disk of sNamedIn, the file that names it, and any other is next to sNamedIn. NULL if there is none.
	//	The same as Get() otherwise.
	const Image *GetNamed(const char *sSmall, const char *sLarge, const char *sNamedIn, int iSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
