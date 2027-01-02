////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMMON_VERSION_H_
#define _COMMON_VERSION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The version of TightOS, Major.Minor.Patch. Major and Minor are of what applications are built against: the system calls
        and the libraries. See "Documentation/Kernel/Compatibility.md".

    An application or library has the numbers that it was built with. TightOS runs it if it has the same Major version, and at
        least that Minor version. So an application for 1.3 runs on 1.7.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TIGHTOS_ABI_MAJOR	1	//Raise for a change that breaks older applications. Minor goes back to 0.
#define TIGHTOS_ABI_MINOR	5	//Raise when something is only added. Patch goes back to 0.
#define TIGHTOS_ABI_PATCH	0	//Raise for a fix that changes nothing an application is built against. Only displayed.

//The check of the build that old applications keep running: 1 is on, 0 is off. It is off until the first release, as nothing has to keep
//	running yet. To turn it on, see "Documentation/Kernel/Compatibility.md".
#define TIGHTOS_ABI_CHECK	0

//Both in one number, as SYS_SYSTEM_GETVERSION has them.
#define TIGHTOS_VERSION(uMajor, uMinor)	(((uMajor) << 16) | (uMinor))
#define TIGHTOS_VERSION_MAJOR(uVersion)	((uVersion) >> 16)
#define TIGHTOS_VERSION_MINOR(uVersion)	((uVersion) & 0xFFFFu)

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
