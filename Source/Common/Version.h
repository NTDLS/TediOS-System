////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMMON_VERSION_H_
#define _COMMON_VERSION_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The version of what applications are built against: the system calls and the libraries. Nothing else has a number.
        See "Documentation/Kernel/Compatibility.md".

    An application or library has the numbers that it was built with. TediOS runs it if it has the same Major version, and at
        least that Minor version. So an application for 1.3 runs on 1.7.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////

#define TEDIOS_ABI_MAJOR	1	//Raise for a change that breaks older applications. Minor goes back to 0.
#define TEDIOS_ABI_MINOR	2	//Raise when something is only added.

//The check of the build that old applications keep running: 1 is on, 0 is off. It is off until the first release, as nothing has to keep
//	running yet. To turn it on, see "Documentation/Kernel/Compatibility.md".
#define TEDIOS_ABI_CHECK	0

//Both in one number, as SYS_SYSTEM_GETVERSION has them.
#define TEDIOS_VERSION(uMajor, uMinor)	(((uMajor) << 16) | (uMinor))
#define TEDIOS_VERSION_MAJOR(uVersion)	((uVersion) >> 16)
#define TEDIOS_VERSION_MINOR(uVersion)	((uVersion) & 0xFFFFu)

////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
