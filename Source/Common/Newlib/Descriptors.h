////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _NEWLIB_DESCRIPTORS_H_
#define _NEWLIB_DESCRIPTORS_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    What a file number stands for, for Files.cpp and Sockets.cpp.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct SOCKETSTATE;

enum FILEKIND {
	KIND_FILE,
	KIND_DIRECTORY,		//Only for fstat().
	KIND_INPUT,
	KIND_OUTPUT,
	KIND_NOTHING,		//NULL_DEVICE: empty, and forgets what is written.
	KIND_SOCKET			//See Sockets.cpp.
};

//What a number stands for. dup() makes two numbers for one of these.
struct OPENFILE {
	FILEKIND Kind;
	uint uReferences;		//The numbers, and the calls that use it now. gFilesLock is for this one.
	int iFlags;				//O_*
	bool bDelete;			//When it is closed.
	bool bSetTime;			//Modified is set when it is closed, see futimens().
	SYSFILETIME Modified;
	uint uHandle;
	ui64 uPosition;			//For C.
	ui64 uHandlePosition;	//For the kernel, or NO_POSITION when it is not known.
	char *sPath;

	//KIND_INPUT without a pipe: the line that was typed, and how much of it was read.
	char *sLine;
	uint uLineLength;
	uint uLineRead;

	//KIND_SOCKET, see Sockets.cpp. uHandle is that of the network, 0 if it has none yet.
	struct SOCKETSTATE *pSocket;

	Mutex Lock;				//For everything but uReferences.
};

//The file of a number for as long as this object exists, also when another thread closes it. NULL with errno if there is none.
class UsedFile {
public:
	UsedFile(int iFile);
	~UsedFile(void);

	OPENFILE *operator->(void) const { return this->pFile; }
	OPENFILE *Get(void) const { return this->pFile; }

private:
	UsedFile(const UsedFile &);
	UsedFile &operator=(const UsedFile &);

	OPENFILE *pFile;
};

namespace Newlib {
	//Gives the file the lowest number from iFirst on. -1 with errno if all are used.
	int AddNumber(OPENFILE *pFile, int iFirst);
	bool ReleaseFile(OPENFILE *pFile);	//One reference less. The last one closes it, false if that failed.

	//Sockets.cpp
	bool CloseSocket(OPENFILE *pFile);	//What the socket has. False if that failed.
	int BytesToRead(int iFile, int *pBytes);	//For FIONREAD.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
