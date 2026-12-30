////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_APPSETTINGS_H_
#define _API_APPSETTINGS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    AppSettings: whole numbers and short texts with a name that an application keeps on the disk, like settings and best times. They are in
        Settings.yaml next to the application, with a line like "best: 42" for each.

    An application with a directory of its own has its files in there. Everywhere else, like in Apps and Services, their names start with that of the application:
        C:\Apps\Snake\Snake.bxe         C:\Apps\Snake\Settings.yaml               C:\Apps\Snake\Eat.wav
        C:\Services\SshServ.bxe         C:\Services\SshServ.bxe.yaml              C:\Services\SshServ.bxe.Log.txt

            AppSettings Data("Snake");				//Reads the file, if there is one.
            if(iScore > Data.Get("best", 0))
            {
                Data.Set("best", iScore);
                Data.Save();
            }
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "SystemCall.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define APPSETTINGS_MAX_VALUES		32
#define APPSETTINGS_NAME_SIZE		32		//With the zero at the end.
#define APPSETTINGS_TEXT_SIZE		64

class AppSettings {
public:
	//Reads it. sFile: for an application that has more than one file of settings.
	AppSettings(const char *sApplicationName, const char *sFile = "Settings.yaml");

	int Get(const char *sName, int iDefault = 0) const;
	void Set(const char *sName, int iValue);	//Letters, digits and _ in the name. Nothing when there are too many.
	const char *GetText(const char *sName, const char *sDefault = "") const;	//Until the next change.
	void SetText(const char *sName, const char *sText);	//One line, cut off when it does not fit in APPSETTINGS_TEXT_SIZE.
	bool Save(void);						//False if it could not be written, like on a CD.

	//The path of a file or directory that belongs to an application, see above: GetPath("Snake", "Eat.wav", sPath). It does not have to exist, but the
	//	directory that it is in does. The application can also be another one, like Desktop. Room for APPLICATION_MAX_PATH.
	static void GetPath(const char *sApplicationName, const char *sFile, char *sOut);

private:
	struct VALUE {
		char sName[APPSETTINGS_NAME_SIZE];
		char sText[APPSETTINGS_TEXT_SIZE];	//Also of a number.
	};

	void Load(void);
	int Find(const char *sName) const;		//-1 if there is none.

	char sPath[APPLICATION_MAX_PATH];
	VALUE Values[APPSETTINGS_MAX_VALUES];
	int iCount;

private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
