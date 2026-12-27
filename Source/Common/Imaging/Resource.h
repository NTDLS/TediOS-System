////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _IMAGING_RESOURCE_H_
#define _IMAGING_RESOURCE_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Resource: a file that was compiled into the application, like a picture or a sound. Visual Dev makes one for each picture and file of
        Resources.yaml, in Resources.h, with the name that it has there:

            #include "Resources.h"
            ...
            this->OpenButton.SetImage(Resources::Open.GetImage());
            this->HelpBox.SetText(Resources::Help.Text());

    See Documentation/Guide/Resources.md. The texts of Resources.yaml are no Resource, but a const char []: SetText(Resources::Welcome).
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Image.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The compiler fills it in, without a constructor: it is there before anything runs, and console applications do not run constructors of globals.
struct Resource {
	const byte *Data(void) const { return this->pData; }	//The bytes of the file.
	uint Size(void) const { return this->uSize; }
	const char *Text(void) const { return (const char *)this->pData; }	//The same: there is always a 0 after the last byte.

	//The picture in it, NULL if it is none. Made the first time and kept until the process exits: all callers get the same Image, which they must
	//	not change or delete. It can be called from any thread.
	Image *GetImage(void);

	const byte *pData;
	uint uSize;
	Image *pImage;
	bool bNoImage;		//It was tried.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
