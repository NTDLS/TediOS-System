////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FORMS_FILEICONS_H_
#define _FORMS_FILEICONS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    FileIcons: the icon that a file has in lists and on the desktop, the same everywhere. It is in the Forms library, so every application with forms
        has it, and the file dialog too:

            const int iItem = this->Files.Add("Notes.txt", NULL, ICON_FILE);
            this->Files.SetItemImage(iItem, FileIcons::Get("C:\\Files\\Notes.txt", ICON_SIZE));

    An application has its own icon. A shortcut has the one that it names, or else that of what it opens. Any other file has the one of its
        extension, from "icons:" of System\Associations.yaml, see Documentation/Libraries/Associations.md.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Imaging/Image.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace FileIcons {
	//The icon of the file at sPath, a complete path, iSize pixels if it has that size. NULL if it has none, and for a directory: then ICON_* is what
	//	to display. It is kept until the process exits: do not change or delete it.
	const Image *Get(const char *sPath, int iSize);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
