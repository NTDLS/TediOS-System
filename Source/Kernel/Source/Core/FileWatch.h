////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _FILEWATCH_H_
#define _FILEWATCH_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../../../Common/SysCall.H"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Turns the system calls that change files into the events of SYS_FILE_WATCH. The watches themselves are channels, see Ipc.h.
//	Before() looks at a call before it is done, After() tells the watches once it worked.
namespace FileWatch {
	typedef struct _tag_Change {
		uint uCall;							//0: nothing to tell.
		uint uHandle;						//Of a call on an open file.
		uint uMode;							//Of SYS_FILE_OPEN.
		bool bExisted;						//Of SYS_FILE_OPEN with FILE_CREATE.
		char sPath[APPLICATION_MAX_PATH];	//Normalized, "" if it is not known.
		char sNewPath[APPLICATION_MAX_PATH];
	} CHANGE;

	//sFirst and sSecond are the paths of the call, checked to be texts of the process, NULL if it has none.
	void Before(CHANGE *pChange, uint uCall, uintptr_t uFirstParameter, uintptr_t uSecondParameter, const char *sFirst, const char *sSecond);
	void After(const CHANGE *pChange, uintptr_t uResult);
	uint Create(const char *sPath, uint uFlags);	//See SYS_FILE_WATCH. The directory has to be there, the caller checks that.
	void CloseProcess(uint uProcessId);				//Its files are closed.
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
