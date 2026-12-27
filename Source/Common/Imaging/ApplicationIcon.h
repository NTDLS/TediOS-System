////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_APPLICATIONICON_H_
#define _IMAGING_APPLICATIONICON_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    ApplicationIcon: the icon that an application has in its own file, read without starting it. Visual Dev puts it there, from "icon" in
        Resources.yaml:

            Image Icon;
            if(ApplicationIcon::Load("C:\\Projects\\Hello\\Bin\\Hello.bxe", ICONS_SMALL, &Icon)) ...

    In the file it is the section APPLICATIONICON_SECTION, which is not loaded into memory with the application. It has one PNG file for each size,
        each after its size in bytes (a uint), and each such pair starts at a multiple of APPLICATIONICON_ALIGNMENT.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Image.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APPLICATIONICON_SECTION		".tedios.icon"
#define APPLICATIONICON_ALIGNMENT	8

namespace ApplicationIcon {
	//iSize pixels, made smaller from the next larger one if there is none of that size. A smaller one stays as it is. False if the application has none.
	//	A PNG file is an icon itself.
	bool Load(const char *sPath, int iSize, Image *pOut);

	//The same for lists and the desktop: read again only when the file has changed. NULL if it has none. The Image is kept until the process exits:
	//	do not change or delete it.
	const Image *Get(const char *sPath, int iSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
