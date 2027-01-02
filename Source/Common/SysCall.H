////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _COMMON_SYSCALL_H_
#define _COMMON_SYSCALL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The contract between the kernel and the processes it runs.

    A process calls the kernel with the instruction "syscall":
        EAX = SYS_* number, RSI/RDX/R10/R8/R9 = parameters, result is returned in RAX. RCX and R11 are lost, the processor
        uses them. SysCall() in "Application/API/SystemCall.S" does this.

    Processes run in user mode (ring 3), which gives these rules:
        - The kernel never calls back into a process.
        - The kernel never returns pointers to its own data, it fills in a buffer supplied by the caller.
        - Processes cannot use privileged instructions or I/O ports, or touch memory that is not theirs.
            The kernel terminates a process that tries.

    This is what applications are built against, and it stays: see "Documentation/Kernel/Compatibility.md" before changing anything.
        - A new call gets the next free number of its group, and raises TIGHTOS_ABI_MINOR. A number is never used again.
        - A structure does not get larger. A new field takes the place of reserved ones, which are 0 in what a process passes to the kernel.
        - An unused flag or value is refused, so that it can get a meaning later.
    The build checks what it can, against "Source/Abi".
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Types.H"
#include "Version.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SYSCALL_INVALID			0xFFFFFFFFu //Returned for an unknown SYS_* number.
#define PIPE_TIMEOUT			0xFFFFFFFFu //SYS_PIPE_READ
#define PIPE_ERROR				0xFFFFFFFEu
#define PIPE_MAX_INPUT			(16 * 1024 * 1024)
#define CLIPBOARD_MAX_SIZE		(80 * 1024 * 1024)	//The largest screen fits as a picture.
#define CLIPBOARD_TEXT			1			//What it has: characters, and lines that end with "\n".
#define CLIPBOARD_FILES			2			//A CLIPFILES_* and a "\n", then complete paths, each with a "\n" after it.
#define CLIPBOARD_PICTURE		3			//A CLIPPICTURE, then its pixels.
#define CLIPFILES_COPY			'C'
#define CLIPFILES_MOVE			'M'			//Whoever pastes them moves them, and makes the clipboard empty.
#define INPUT_NONE				0			//Instead of the id of an input.
#define INPUT_OWN				0xFFFFFFFFu	//The input of this process, if it has one.
#define PIPESTATE_OUTPUT		0x0001u		//SYS_PIPE_GETSTATE
#define PIPESTATE_INPUT			0x0002u
#define WAIT_FOREVER			0xFFFFFFFFu //A timeout, for SYS_PROCESS_WAIT, SYS_THREAD_WAIT and SYS_THREAD_WAITON.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

//The groups of system calls: the second byte of their number.
#define SYS_GROUP_MASK			0xFF00u
#define SYS_GROUP_ATA			0x2000u
#define SYS_GROUP_SFS			0x2100u
#define SYS_GROUP_FILE			0x2200u
#define SYS_GROUP_NETWORK		0x3000u

enum SYSCALLNUMBER {
	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Memory: 0x01xx.
	SYS_MEM_GROWHEAP               = 0x0101,	//(uint uPages) -> address of the new zeroed pages or NULL
												//	The first call returns PROCESS_HEAP_ADDRESS, every next call continues where the last one ended.
	SYS_MEM_GETINFO                = 0x0102,	//(SYSMEMORYINFO *pOut)
	SYS_MEM_RESERVE                = 0x0103,	//(uintptr_t uAt, uintptr_t uBytes, uintptr_t uAlignment) -> the address, 0 if it failed. Keeps addresses from
												//	PROCESS_MEMORY_ADDRESS free for this process, without memory. uAt 0: anywhere. uAlignment 0: a page.
	SYS_MEM_COMMIT                 = 0x0104,	//(uintptr_t uAddress, uintptr_t uBytes, uint uAccess) -> bool. Zeroed memory for the reserved pages that have none,
												//	with MEMORYACCESS_*. Those that have memory keep what is in it, and their access.
	SYS_MEM_DECOMMIT               = 0x0105,	//(uintptr_t uAddress, uintptr_t uBytes) -> bool. Frees the memory, the addresses stay reserved.
	SYS_MEM_PROTECT                = 0x0106,	//(uintptr_t uAddress, uintptr_t uBytes, uint uAccess) -> bool. All of it has to be committed, except with
												//	MEMORYACCESS_NONE, which leaves what is not.
	SYS_MEM_RELEASE                = 0x0107,	//(uintptr_t uAddress, uintptr_t uBytes) -> bool. Frees the memory and the addresses, of all or part of what was
												//	reserved.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//The text screen: 0x02xx.
	SYS_SCREEN_PUTCH               = 0x0201,	//(uint uCharacter, bool bScroll). A code point, text is UTF-8.
	SYS_SCREEN_PUTS                = 0x0202,	//(const char *sText)
	SYS_SCREEN_GOTOXY              = 0x0203,	//(ushort uX, ushort uY)
	SYS_SCREEN_SETATTRIB           = 0x0204,	//(ushort uAttrib)
	SYS_SCREEN_CLS                 = 0x0205,	//()
	SYS_SCREEN_SHOWCURSOR          = 0x0206,	//(bool bShow)
	SYS_SCREEN_GETINFO             = 0x0207,	//(SYSSCREENINFO *pOut)
	SYS_SCREEN_READ                = 0x0208,	//(void *pOut, uint uBytes) -> bool
	SYS_SCREEN_WRITE               = 0x0209,	//(const void *pIn, uint uBytes) -> bool

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Graphics: 0x03xx.
	//Graphics. Every process starts in text mode, and the kernel returns to it when the process exits or starts another one.
	//	Text that is printed in graphics mode becomes visible after that.
	SYS_GRAPHICS_GETMODE           = 0x0301,	//(uint uIndex, GRAPHICSMODE *pOut) -> bool, false if there are no more modes
	SYS_GRAPHICS_START             = 0x0302,	//(uint uWidth, uint uHeight) -> bool, only the sizes of SYS_GRAPHICS_GETMODE
	SYS_GRAPHICS_STOP              = 0x0303,	//()
	SYS_GRAPHICS_DRAW              = 0x0304,	//(const GRAPHICSIMAGE *pImage) -> bool, false in text mode or if it does not fit on the screen
	SYS_GRAPHICS_GETFONT           = 0x0305,	//(void *pOut) -> bool, the font of the BIOS, GRAPHICS_FONT_BYTES in size

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Desktops and forms: 0x04xx.
	//Desktops and forms, see "Documentation/Forms/Design.md". A process belongs to the desktop of the process that
	//	started it. Processes use the Forms library, not these.
	SYS_DESKTOP_CREATE             = 0x0401,	//(uint uWidth, uint uHeight, uint uColor) -> bool. Turns the console of this process into a
												//	desktop, in a size of SYS_GRAPHICS_GETMODE. False if it is on a desktop already.
	SYS_DESKTOP_GETINFO            = 0x0402,	//(SYSDESKTOPINFO *pOut) -> bool, false if this process is on no desktop.
	SYS_DESKTOP_LIST               = 0x0403,	//(SYSFORMINFO *pOut, uint uMaxCount) -> number of forms on the desktop of this process,
												//	from the top down, also those that did not fit.
	SYS_DESKTOP_SETWORKAREA        = 0x0404,	//(int iX, int iY, uint uWidth, uint uHeight) -> bool. For the owner of the desktop: the
												//	part of the screen that maximized forms get, all but the taskbar.
	SYS_FORM_CREATE                = 0x0405,	//(const FORMCREATE *pIn) -> the handle of a new form, 0 if it failed. It is hidden.
	SYS_FORM_DESTROY               = 0x0406,	//(uint uForm) -> bool
	SYS_FORM_SETBOUNDS             = 0x0407,	//(uint uForm, int iX, int iY, uint uWidth, uint uHeight) -> bool. A new size keeps the
												//	pixels at the top left, and it is displayed in that size when it is drawn.
	SYS_FORM_SETSTATE              = 0x0408,	//(uint uForm, uint uState) -> bool, FORMSTATE_*. Also for the owner of the desktop.
	SYS_FORM_SETTITLE              = 0x0409,	//(uint uForm, const char *sTitle) -> bool
	SYS_FORM_ACTIVATE              = 0x040A,	//(uint uForm) -> bool. To the top of its layer, it gets the keys. For any form of the
												//	desktop that this process is on, a minimized one is displayed again.
	SYS_FORM_GETPIXELS             = 0x040B,	//(uint uForm) -> address of the pixels of the form, uWidth * uHeight of 0x00RRGGBB. The
												//	kernel uses the same memory. It moves when the form gets a new size.
	SYS_FORM_DRAW                  = 0x040C,	//(uint uForm, uint uX, uint uY, uint uWidth, uint uHeight) -> bool. Displays a part of the
												//	form, after the process has changed its pixels.
	SYS_FORM_WAITEVENT             = 0x040D,	//(FORMEVENT *pOut, uint uTimeout) -> bool, false if the time was up or CTRL+C came.
												//	For all forms of this process.
	SYS_DESKTOP_JOIN               = 0x040E,	//(bool bJoin) -> bool, false if no desktop runs. With bJoin, a process that is on no
												//	desktop gets on the one that runs, else it only looks.
	SYS_DESKTOP_SETSIZE            = 0x040F,	//(uint uWidth, uint uHeight) -> bool. For a process on the desktop: another size of SYS_GRAPHICS_GETMODE. The forms
												//	stay, and get a FORMEVENT_SCREENSIZE. False if it could not be set: it keeps the size that it had.
	SYS_DESKTOP_PREFERENCES        = 0x0410,	//() -> bool, false if this process is on no desktop. Each process with a form on it gets a FORMEVENT_PREFERENCES.
	SYS_DRAG_START                 = 0x0411,	//(uint uForm, const void *pIn, uint uBytes, uint uButton) -> bool. While this button is down on a form of this process: files
												//	are dragged, in the format of CLIPBOARD_FILES. Until it is released, or Esc, no form gets the mouse or keys: the one
												//	under the pointer gets FORMEVENT_DRAG, FORMEVENT_DRAGLEAVE and FORMEVENT_DROP, and in the end this one gets
												//	FORMEVENT_DRAGEND. False if the button is up already.
	SYS_DRAG_GET                   = 0x0412,	//(uint uId, void *pOut, uint uBytes) -> how many bytes were dragged, also if they did not fit. uId is the uData of the
												//	event. 0 if something else is dragged since then.
	SYS_FORM_SETPREVIEW            = 0x0413,	//(uint uForm, const FORMPREVIEW *pIn) -> bool. While a form is dragged: displays where it would go, below it and over all
												//	other forms. NULL, or the end of the form, removes it. A desktop has one.
	SYS_DESKTOP_CAPTURE            = 0x0414,	//(uint uForm, uint *pOut, uint uWidth, uint uHeight) -> bool. The pixels of any form of the desktop, also when others cover it
												//	or when it is minimized. 0 for the whole screen as it is, without the pointer. False if it has another size than that.
	SYS_FORM_DESCRIBE              = 0x0415,	//(uint uForm, char *pOut, uint uBytes, uint uTimeout) -> the length of the text, also if it did not fit. 0 if the form does
												//	not answer. Any form: its process gets a FORMEVENT_DESCRIBE. See FormDescription.h for the text.
	SYS_FORM_ANSWER                = 0x0416,	//(uint uId, const char *pIn, uint uBytes) -> bool, the answer to that event. False if nobody waits for it any more.
	SYS_FORM_REQUESTCLOSE          = 0x0417,	//(uint uForm) -> bool. As if the user closes it: it can ask a question first. Any form.
	SYS_FORM_SETICON               = 0x0418,	//(uint uForm, const uint *pIn) -> bool. FORM_ICON_SIZE * FORM_ICON_SIZE pixels of 0xAARRGGBB, for the taskbar. NULL for none.
	SYS_FORM_GETICON               = 0x0419,	//(uint uForm, uint *pOut) -> bool, false if it has none. Any form of the desktop.
	SYS_FORM_SETPOINTER            = 0x041A,	//(uint uForm, uint uShape) -> bool, POINTER_*. What the pointer looks like while this form gets the mouse.
	SYS_FORM_SETLAYER              = 0x041B,	//(uint uForm, uint uLayer) -> bool. 0, FORM_BOTTOM or FORM_TOPMOST: it goes to the top of that layer.
	SYS_FORM_SETTRAY               = 0x041C,	//(uint uForm, const SYSTRAYICON *pIn) -> bool. An icon of this form beside the clock, also while
												//	it is hidden or minimized. NULL removes it.
	SYS_FORM_GETTRAY               = 0x041D,	//(uint uForm, SYSTRAYICON *pOut) -> bool, false if it has none. Any form of the desktop.
	SYS_FORM_CLICKTRAY             = 0x041E,	//(uint uForm, uint uWhat, int iX, int iY) -> bool. Only for the owner of the desktop, the taskbar: the
												//	form gets a FORMEVENT_TRAY with TRAY_* and the place on the screen.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Keyboard and mouse: 0x05xx.
	SYS_KBD_GETTEXT                = 0x0501,	//(char *sText, int iMaxSize, LINEINPUT *pLine) -> bool, false if CTRL+C cancelled it, or Ctrl+Z on an empty line ended the
												//	input. Starts with an empty line, *pLine is 0.
	SYS_KBD_GETKEY                 = 0x0502,	//(KEYPRESS *pOut, bool bWait) -> bool, false if no key has been pressed and bWait is false
	SYS_KBD_GETBREAK               = 0x0503,	//() -> bool, CTRL+C has been pressed
	SYS_KBD_SETBREAK               = 0x0504,	//(bool bValue) -> previous value
	SYS_KBD_GETSTATE               = 0x0505,	//(KEYSTATE *pOut) -> bool, the keys that are down now. False, and no keys, if another process has the
												//	keyboard: its console must be in front, or on a desktop, the active form must be its own.
	//Mouse, only in graphics mode:
	SYS_MOUSE_SHOWPOINTER          = 0x0506,	//(bool bShow) -> bool, false if there is no mouse. Every process starts without the pointer.
	SYS_MOUSE_GETEVENT             = 0x0507,	//(MOUSEEVENT *pOut) -> bool, false if nothing has happened. Does not wait.
	SYS_MOUSE_CAPTURE              = 0x0508,	//(bool bCapture) -> bool. Hides the pointer and keeps it where it is, for SYS_MOUSE_GETMOTION. Only for the
												//	process that has the keyboard, see SYS_KBD_GETSTATE. Ends when another form or console gets it.
	SYS_MOUSE_GETMOTION            = 0x0509,	//(MOUSEMOTION *pOut) -> bool, how far the mouse moved since the last time. False when it is not captured
												//	(anymore).
	SYS_INPUT_WAIT                 = 0x050A,	//() Waits for a key or a mouse event, which the process can then get without waiting.
												//	Also returns when CTRL+C has been pressed, see SYS_KBD_GETBREAK.
	SYS_KBD_BREAKASKEY             = 0x050B,	//(bool bKey) -> previous value. With true, CTRL+C is a KEYPRESS for this process like all others, and ends no wait: for an
												//	application that passes the keys on to another system. Every process starts without it.
	SYS_KBD_HASKEY                 = 0x050C,	//() -> bool, a key was pressed that SYS_KBD_GETKEY has not taken yet. It stays.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Serial ports: 0x06xx.
	//Serial ports, 0 is COM1. The log of the kernel stops while a process uses COM1. The kernel closes the ports when the
	//	process exits or starts another one.
	SYS_SERIAL_OPEN                = 0x0601,	//(uint uPort) -> bool, false if there is no such port
	SYS_SERIAL_CLOSE               = 0x0602,	//(uint uPort)
	SYS_SERIAL_READ                = 0x0603,	//(uint uPort, void *pOut, uint uBytes) -> bytes read. Does not wait.
	SYS_SERIAL_WRITE               = 0x0604,	//(uint uPort, const void *pIn, uint uBytes) -> bool
	SYS_SERIAL_WAIT                = 0x0605,	//(uint uMilliseconds) Waits until there is something to read, or CTRL+C has been pressed.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Time: 0x07xx.
	SYS_TIME_GETTIME               = 0x0701,	//(SystemTime *pOut)
	SYS_TIME_GETDATE               = 0x0702,	//(SystemDate *pOut)
	SYS_TIME_GETTICKS              = 0x0703,	//() -> milliseconds since boot, 64 bits
	SYS_TIME_SLEEP                 = 0x0704,	//(milliseconds) -> 1, or 0 when CTRL+C ended it early. Uses no CPU meanwhile.
	SYS_TIME_GETUTC                = 0x0705,	//(SYSFILETIME *pOut). Now in UTC, like the times of files.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Processes: 0x08xx.
	SYS_PROCESS_RUN                = 0x0801,	//(const char *sPath, const char *sArguments, int *pExitCode, uint uInputId, const char *sDirectory) ->
												//	PROCESSRESULT, returns when the process exits. The id is of SYS_INPUT_CREATE, INPUT_OWN or INPUT_NONE. sDirectory, the
												//	last argument of each call that starts a process, is the current directory that the new one starts in: a complete
												//	path of a directory that exists, or NULL or empty for that of this process.
	SYS_PROCESS_GETARGUMENTS       = 0x0802,	//(char *sOut, uint uMaxSize) -> the length of the text that SYS_PROCESS_RUN was called with, also if
												//	it did not fit
	SYS_PROCESS_GETPATH            = 0x0803,	//(char *sOut, uint uMaxSize), the file of the process, like "C:\Apps\FileMan.bxe".
	SYS_PROCESS_GETDIRECTORY       = 0x0804,	//(char *sOut, uint uMaxSize), the current directory, like "C:\Folder". Empty if it has none.
	SYS_PROCESS_SETDIRECTORY       = 0x0805,	//(const char *sPath) -> bool, a complete path of a directory that exists.
												//	A process starts in the current directory of the process that started it, unless that one says another, see SYS_PROCESS_RUN.
	SYS_PROCESS_START              = 0x0806,	//(const char *sPath, const char *sArguments, uint *pId, 0, const char *sDirectory) -> PROCESSRESULT, PROCESS_EXITED
												//	if it started. It runs at the same time, on a console of its own: see SYS_PROCESS_SHOW.
	SYS_PROCESS_WAIT               = 0x0807,	//(uint uId, uint uTimeout, int *pExitCode) -> PROCESSRESULT of the process when it exited,
												//	PROCESS_RUNNING if the time was up or CTRL+C came first. PROCESS_NOT_FOUND once the
												//	kernel has freed a started process: wait before it exits to get its result.
	SYS_PROCESS_KILL               = 0x0808,	//(uint uId) -> bool. Terminates the process, and the processes that it runs and waits for. For a
												//	process that exited and whose console this one hosts: throws that away.
	SYS_PROCESS_SHOW               = 0x0809,	//(uint uId) -> bool. Brings the console of the process to the front, false if there is no
												//	such process. Alt+F1 goes back to the console of the shell.
	SYS_PROCESS_LIST               = 0x080A,	//(PROCESSINFO *pOut, uint uMaxCount) -> number of processes, also those that did not fit.
												//	Nothing is kept of a process that has exited.
	SYS_PROCESS_GETID              = 0x080B,	//() -> the id of this process.
	//Environment variables, like PATH. Each process has its own, and starts with a copy of those of the process that
	//	started it. Names are not case sensitive.
	SYS_ENV_GET                    = 0x080C,	//(const char *sName, char *sOut, uint uMaxSize) -> the length of the value, also if it did not fit. 0 if there is no such variable
	SYS_ENV_SET                    = 0x080D,	//(const char *sName, const char *sValue) -> bool, an empty value removes it
												//	False if the name is not valid (letters, digits and _) or there is no room.
	SYS_ENV_ENUM                   = 0x080E,	//(uint uIndex, char *sOut, uint uMaxSize) -> the length of "NAME=value" of each, also if it did not fit. 0 after the last
	SYS_EXIT                       = 0x080F,	//(int iExitCode) Terminates the process, does not return.
	SYS_ABORT                      = 0x0810,	//(const char *sReason) Terminates the process as crashed, does not return.
	SYS_INSTANCE_CLAIM             = 0x0811,	//(const char *sKey) -> bool. False if another process of the same application, on the same desktop, has this key: its
												//	form comes to the front. Otherwise the key is that of this process now. Upper and lower case are the same.
	SYS_INSTANCE_SETKEY            = 0x0812,	//(const char *sKey) -> bool. Another key for this process.
	SYS_PROCESS_GETFAILEDVERSION   = 0x0813,	//() -> the TIGHTOS_VERSION() that the application needs for which SYS_PROCESS_RUN or START of this process last returned
												//	PROCESS_TOO_OLD or PROCESS_TOO_NEW.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Consoles, pipes and inputs: 0x09xx.
	//Hosted consoles: a process that displays the console of another one in its form, like Cmd. Processes use the
	//	ConsoleView of the Forms library, not these. uId is the process that SYS_CONSOLE_START started, only its host can
	//	use these. When the host ends, so does that process.
	SYS_CONSOLE_START              = 0x0901,	//(const char *sPath, const char *sArguments, uint *pId, const SYSCONSOLESTART *pOptions, const char *sDirectory) ->
												//	PROCESSRESULT, like SYS_PROCESS_START, but this process is the host of its console. A process
												//	on it that uses graphics gets the whole screen until it stops. pOptions can be NULL.
	SYS_CONSOLE_GETINFO            = 0x0902,	//(uint uId, SYSCONSOLEINFO *pOut) -> bool. After this, the next change of the console posts
												//	a FORMEVENT_CONSOLE. False once it was killed, its text is gone then.
	SYS_CONSOLE_READ               = 0x0903,	//(uint uId, uint uLine, uint uCount, SCREENCELL *pOut) -> bool. Lines as SYSCONSOLEINFO counts
												//	them, uWidth cells each.
	SYS_CONSOLE_SENDKEY            = 0x0904,	//(uint uId, const KEYPRESS *pKey) -> bool, false if it ended or does not read its keys.
	SYS_CONSOLE_BREAK              = 0x0905,	//(uint uId) -> bool. CTRL+C, for the process that runs on the console now.
	SYS_CONSOLE_WAIT               = 0x0906,	//(uint uId, uint uTimeout) -> bool. Waits for the next change after SYS_CONSOLE_GETINFO, for a
												//	host without forms. False if the time was up, CTRL+C came, or there is no such console.
	//Pipes: a process whose text goes to the process that started it. Use PipedProcess, not these.
	SYS_PIPE_START                 = 0x0907,	//(const char *sPath, const char *sArguments, uint uInputId, uint *pId, const char *sDirectory) -> PROCESSRESULT, like
												//	SYS_PROCESS_START. The id is of SYS_INPUT_CREATE, INPUT_OWN or INPUT_NONE.
	SYS_PIPE_READ                  = 0x0908,	//(uint uId, void *pOut, uint uBytes, uint uTimeout) -> bytes read, 0 when the process exited
												//	and all was read, PIPE_TIMEOUT if the time was up or CTRL+C came, or PIPE_ERROR.
	SYS_PIPE_CLOSE                 = 0x0909,	//(uint uId, int *pExitCode) -> PROCESSRESULT, PROCESS_RUNNING if it had not ended: this ends it.
	SYS_PIPE_GETINPUT              = 0x090A,	//(void *pOut, uint uBytes) -> bytes, 0 at the end, without input, or when CTRL+C came. Waits until there are some.
												//	For the process that was started.
	SYS_PIPE_GETSTATE              = 0x090B,	//() -> PIPESTATE_*: does the text of this process go to a pipe, and does it have an input?
	//Inputs: bytes that this process writes, and another one reads with SYS_PIPE_GETINPUT, both at the same time.
	SYS_INPUT_CREATE               = 0x090C,	//(uint uSize) -> id, or 0 without memory. It holds uSize bytes that were not read yet, at most PIPE_MAX_INPUT.
	SYS_INPUT_WRITE                = 0x090D,	//(uint uId, const void *pIn, uint uBytes) -> bool. Waits while it is full. False if CTRL+C came, or if every
												//	process that had it has ended.
	SYS_INPUT_END                  = 0x090E,	//(uint uId), that was all. It is freed once nobody reads it any more. When no process had it yet, it waits for one:
												//	then a second call frees it.
	//Consoles that run already, see HostedConsole.
	SYS_CONSOLE_ATTACH             = 0x090F,	//(uint uProcessId, uint *pId) -> bool. This process becomes the host of the console that
												//	the process is on. *pId is its id for the other SYS_CONSOLE_* calls. False for the
												//	first console, one of a desktop, one with a host, in graphics mode, or with a pipe.
	SYS_CONSOLE_DETACH             = 0x0910,	//(uint uId) -> bool. Lets go of an attached console, its processes go on. The same happens
												//	when the host ends.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Threads: 0x0Axx.
	//Threads of a process. They share its memory, files and console, and run on all CPUs at once. Use CreateThread()
	//	and the MUTEX and EVENT of "Common/Application/API.h", which only make these calls when a thread has to wait.
	SYS_THREAD_CREATE              = 0x0A01,	//(void *pEntry, void *pStack, void *pArgument, uint *pId) -> bool. The thread starts at
												//	the entry address, with rsp at the stack address and the argument in rdi, like a function
												//	that was called with it. The process provides the stack.
	SYS_THREAD_EXIT                = 0x0A02,	//(int iExitCode), ends this thread. The process exits when its last thread did, or when
												//	any thread calls SYS_PROCESS_EXIT or crashes.
	SYS_THREAD_WAIT                = 0x0A03,	//(uint uId, uint uTimeout, int *pExitCode) -> PROCESSRESULT: PROCESS_EXITED once the
												//	thread ended, then its id is gone. PROCESS_RUNNING if the time was up or CTRL+C came,
												//	PROCESS_NOT_FOUND if this process has no such thread.
	SYS_THREAD_GETID               = 0x0A04,	//() -> the id of this thread, unique in the whole system.
	SYS_THREAD_WAITON              = 0x0A05,	//(const uint *pAddress, uint uExpected, uint uTimeout) -> WAITON_*. Waits until
												//	SYS_THREAD_WAKE for the address, if it still holds uExpected. A wake can also come
												//	for another address: check again.
	SYS_THREAD_WAKE                = 0x0A06,	//(const uint *pAddress), wakes every thread of this process that waits on the address.
	SYS_THREAD_YIELD               = 0x0A07,	//(), gives the rest of the time slice to another thread that is ready.
	SYS_THREAD_SETBASE             = 0x0A08,	//(void *pBase) -> bool. The address in the register FS while this thread runs, 0 at its start. Instructions with
												//	"fs:" use it: that is where the variables of a thread are, see Threads.cpp.
	SYS_THREAD_CPUCOUNT            = 0x0A09,	//() -> the number of CPUs that run threads, 1 or more. That many threads can run at once.
	SYS_THREAD_SUSPEND             = 0x0A0A,	//(uint uId) -> bool. Another thread of this process does not run its own code until it is resumed; returns once it
												//	stopped. False also if the caller is being suspended itself. Each call needs its own SYS_THREAD_RESUME.
	SYS_THREAD_RESUME              = 0x0A0B,	//(uint uId) -> bool, false if it was not suspended.
	SYS_THREAD_GETREGISTERS        = 0x0A0C,	//(uint uId, DEBUGREGISTERS *pOut) -> bool. Of a suspended thread of this process: what it has in its own code.
	SYS_THREAD_GETCPUTIME          = 0x0A0D,	//(ui64 *pOut) -> bool. Microseconds that the calling thread has run.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//The system: 0x0Bxx.
	SYS_CPU_GETINFO                = 0x0B01,	//(SYSCPUINFO *pOut, uint uMaxCount) -> number of CPUs, also those that did not fit. Two calls tell
												//	how busy each one was in between: what it was not idle.
	SYS_CPU_GETFEATURES            = 0x0B02,	//() -> CPUFEATURE_*, what a process may use.
	SYS_INTERRUPT_GETINFO          = 0x0B03,	//(uint uIndex, SYSINTERRUPTINFO *pOut) -> bool, false after the last one.
	SYS_INTERRUPT_SETCPU           = 0x0B04,	//(uint uIrq, uint uCpu) -> bool. That CPU handles the interrupts of the device from now on. False if
												//	the system has no such CPU, or can not move the interrupt (bCanMove).
	SYS_RANDOM_GET                 = 0x0B05,	//(void *pOut, uint uBytes), random numbers that nobody can guess, for keys.
	SYS_REBOOT                     = 0x0B06,	//() At once, without asking the forms. Does not return. See SYS_SHUTDOWN.
	SYS_LIBRARY_LIST               = 0x0B07,	//(LIBRARYINFO *pOut, uint uMaxCount) -> number of libraries in memory, also those that did not fit.
	SYS_LIBRARY_GETFAILED          = 0x0B08,	//(char *sOut, uint uMaxSize), the library that made SYS_PROCESS_RUN or START return
												//	PROCESS_NO_LIBRARY or PROCESS_WRONG_LIBRARY, like "FORMS".
	SYS_SYSTEM_GETBOOTDISK         = 0x0B09,	//() -> the drive letter of the disk that TightOS started from, 0 if the kernel does not know. The disk is known when the
												//	files that the boot loader loaded are on it, byte for byte, or when it started from the CD.
	SYS_SYSTEM_ISUEFI              = 0x0B0A,	//() -> bool, has the PC started TightOS with UEFI? Otherwise with a BIOS.
	//The clipboard: one text for all processes, or the paths of files, see CLIPBOARD_*.
	SYS_CLIPBOARD_SET              = 0x0B0B,	//(const void *pIn, uint uBytes, uint uKind) -> what SYS_CLIPBOARD_GETCHANGES is with this, or 0 if it failed.
												//	0 bytes make it empty. At most CLIPBOARD_MAX_SIZE.
	SYS_CLIPBOARD_GET              = 0x0B0C,	//(void *pOut, uint uBytes, uint uKind) -> how many bytes it has, also if they did not fit. 0 if it has another
												//	kind.
	SYS_CLIPBOARD_GETCHANGES       = 0x0B0D,	//() -> a number that is another one after each SYS_CLIPBOARD_SET, never 0.
	SYS_DRIVER_LIST                = 0x0B0E,	//(DRIVERLISTITEM *pOut, uint uMaxCount) -> count, also those that did not fit. By name.
	SYS_SHUTDOWN                   = 0x0B0F,	//(bool bRestart) Returns at once. Every form is asked to close, so that changes can be saved, and after at most 15
												//	seconds the processes are terminated. Then the system turns off, or restarts.
	//Battery, lid and the brightness of the screen.
	SYS_POWER_GETINFO              = 0x0B10,	//(SYSPOWERINFO *pOut) -> bool. What is not known, like on a PC without a battery, has no flag.
	SYS_POWER_SETBRIGHTNESS        = 0x0B11,	//(uint uPercent) -> bool, false if the screen has no brightness that can be set. At least POWER_DIMMEST.
	SYS_SYSTEM_GETVERSION          = 0x0B12,	//() -> TIGHTOS_VERSION(major, minor) of the system that runs, see Version.h.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Channels and shared memory: 0x0Cxx.
	//Channels and shared memory, between processes. Their handles belong to a process, and are closed when it ends.
	SYS_CHANNEL_CREATE             = 0x0C01,	//(uint *pTwo) -> bool: the handles of the two ends of a new channel.
	SYS_CHANNEL_START              = 0x0C02,	//(const char *sPath, const char *sArguments, uint *pChannel, uint *pId, const char *sDirectory) -> PROCESSRESULT, like
												//	SYS_PROCESS_START. *pChannel is connected to the one that the new process gets from SYS_CHANNEL_GETPARENT.
	SYS_CHANNEL_GETPARENT          = 0x0C03,	//() -> the handle of the channel to the process that started this one with SYS_CHANNEL_START, 0 if none did.
	SYS_CHANNEL_SEND               = 0x0C04,	//(uint uChannel, const CHANNELMESSAGE *pMessage, uint uTimeout) -> CHANNEL_*. Waits while the other end has
												//	too much that it did not receive. A channel in pHandles is gone here once it was sent, shared memory is not.
	SYS_CHANNEL_RECEIVE            = 0x0C05,	//(uint uChannel, CHANNELMESSAGE *pMessage, uint uTimeout) -> CHANNEL_*. Waits for the next message.
	SYS_CHANNEL_WAIT               = 0x0C06,	//(const uint *pChannels, uint uCount, uint uTimeout) -> the index of the first one that has a message or is
												//	closed, CHANNEL_WAIT_NONE when the time is up or one of them is not a channel.
	SYS_SHARED_CREATE              = 0x0C07,	//(uintptr_t uBytes) -> the handle of new shared memory, zeroed, 0 if it failed.
	SYS_SHARED_MAP                 = 0x0C08,	//(uint uShared, uint uAccess) -> where it is in this process, 0 if it failed. MEMORYACCESS_READ or WRITE.
												//	SYS_MEM_RELEASE of that address and its size takes it away. It stays when the handle is closed.
	SYS_SHARED_GETSIZE             = 0x0C09,	//(uint uShared) -> its bytes, whole pages, 0 if it is not shared memory.
	SYS_HANDLE_CLOSE               = 0x0C0A,	//(uint uHandle) -> bool. A channel or shared memory.
	SYS_SHARED_DUPLICATE           = 0x0C0B,	//(uint uShared) -> another handle of the same shared memory, 0 if it failed.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//The screen for another system: 0x0Dxx.
	//The screen for somebody at another system, see API/RemoteScreen.h:
	SYS_REMOTE_START               = 0x0D01,	//() -> bool, false if another process does this.
	SYS_REMOTE_STOP                = 0x0D02,	//()
	SYS_REMOTE_READ                = 0x0D03,	//(SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, SCREENCELL *pText) -> bool. pPixels has uWidth * uHeight of
												//	them, and pText SCREEN_TEXT_BYTES.
	SYS_REMOTE_INPUT               = 0x0D04,	//(const SCREENINPUT *pIn, bool bForce) -> bool, false if there is no room for more keys, but not with bForce.
	SYS_REMOTE_SETSIZE             = 0x0D05,	//(uint uWidth, uint uHeight) -> bool. The desktop in front gets this size, from SCREEN_MIN_SIZE to SCREEN_MAX_SIZE,
												//	also when SYS_GRAPHICS_GETMODE does not have it. 0 and 0, or the end of the process, gives it back its own.
	SYS_REMOTE_CAPTURE             = 0x0D06,	//(SYSSCREENSTATE *pOut, uint *pPixels, uint uWidth, uint uHeight, SCREENCELL *pText) -> bool. All of the screen as it is now, with
												//	the parameters of SYS_REMOTE_READ, but without SYS_REMOTE_START. The pixels only if the size is right. uTiles is not used.
	SYS_REMOTE_POINTER             = 0x0D07,	//(uint uShape, SYSPOINTERIMAGE *pOut) -> bool. What the pointer of the mouse looks like as POINTER_*, false for another value.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Sound: 0x0Exx.
	//Sound, see API/Sound.h. A frame is one sample for each of the SOUND_CHANNELS, a short.
	SYS_SOUND_OPEN                 = 0x0E01,	//(uint uFrames) -> id of a stream with a buffer for that many, at most SOUND_MAX_BUFFER. 0 without memory, or when
												//	there are SOUND_MAX_STREAMS.
	SYS_SOUND_WRITE                = 0x0E02,	//(uint uId, const short *pIn, uint uFrames) -> how many there was room for, or SOUND_ERROR. Does not wait.
	SYS_SOUND_PENDING              = 0x0E03,	//(uint uId) -> frames that were not played yet, or SOUND_ERROR.
	SYS_SOUND_CONTROL              = 0x0E04,	//(uint uId, uint uWhat, uint uValue) -> bool. SOUNDCONTROL_*.
	SYS_SOUND_CLOSE                = 0x0E05,	//(uint uId, bool bFinish) -> bool. With bFinish, what is left is still played, unless the process ends.
	SYS_SOUND_SETVOLUME            = 0x0E06,	//(uint uVolume, bool bMuted) -> bool. Of everything, 0 to SOUND_MAX_VOLUME.
	SYS_SOUND_GETSTATE             = 0x0E07,	//(SYSSOUNDSTATE *pOut)
	SYS_SOUND_LISTEN               = 0x0E08,	//(uint uMode) -> bool, false if another process does this, or without memory. SOUNDLISTEN_*.
	SYS_SOUND_READ                 = 0x0E09,	//(short *pOut, uint uFrames) -> frames of everything together that were played since the last time, or SOUND_ERROR. Half
												//	a second is kept.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Disks that a process provides: 0x0Fxx.
	//Disks that a process provides, see API/DriveServer.h. All other processes use them with SYS_FILE_* and SYS_DIR_*, like any disk. They go away
	//	with the process.
	SYS_DRIVE_CREATE               = 0x0F01,	//(SYSDISKINFO *pInOut, bool bHidden) -> id, 0 if it failed. cLetter is the one it should have, and becomes the one that
												//	it got. With bHidden, SYS_SFS_LISTDISKS does not have it, and its letter is a digit.
	SYS_DRIVE_REMOVE               = 0x0F02,	//(uint uId) -> bool. Everything that somebody waits for on it fails with SFSERROR_NO_DISK.
	SYS_DRIVE_SETSPACE             = 0x0F03,	//(uint uId, ui64 uCapacity, ui64 uFree) -> bool, for SYS_SFS_LISTDISKS, which does not ask.
	SYS_DRIVE_NEXT                 = 0x0F04,	//(uint uId, DRIVEREQUEST *pOut, void *pData, uint uTimeout) -> bool, the next thing that somebody wants to know. pData has
												//	DRIVE_MAX_DATA bytes, for DRIVE_WRITE. False if the time ran out first, or the drive is gone.
	SYS_DRIVE_ANSWER               = 0x0F05,	//(uint uId, const DRIVEANSWER *pIn, const void *pData) -> bool, in any order. False if nobody waits for it any more:
												//	what DRIVE_OPEN has opened can be closed then.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Debugging and looking into the system: 0x10xx.
	//Debugging another process, see API/ProcessDebugger.h. The memory and registers only while it is stopped.
	SYS_DEBUG_EXPECT               = 0x1001,	//(const char *sPath) -> id, 0 if there are too many. The next process with this file, that this process or one that it
												//	started starts, stops before its first instruction: DEBUGEVENT_STARTED.
	SYS_DEBUG_WAIT                 = 0x1002,	//(uint uId, uint uTimeout, DEBUGEVENT *pOut) -> bool, the next thing that happens. Then all of its threads are stopped.
	SYS_DEBUG_CONTINUE             = 0x1003,	//(uint uId, const DEBUGCONTINUE *pIn) -> bool
	SYS_DEBUG_BREAK                = 0x1004,	//(uint uId) -> bool. Stops it: DEBUGEVENT_BREAK. False if it is stopped already, or did not start yet.
	SYS_DEBUG_END                  = 0x1005,	//(uint uId, bool bKill) The process goes on by itself, or is terminated. That also happens when this process exits.
	SYS_DEBUG_READ                 = 0x1006,	//(uint uId, uintptr_t uAddress, void *pOut, uint uBytes) -> bytes, less if not all of it is there. At most DEBUG_MAX_DATA.
	SYS_DEBUG_WRITE                = 0x1007,	//(uint uId, uintptr_t uAddress, const void *pIn, uint uBytes) -> bool. Also to code: other processes do not get the change.
	SYS_DEBUG_GETREGISTERS         = 0x1008,	//(uint uId, uint uThread, DEBUGREGISTERS *pOut) -> bool
	SYS_DEBUG_SETREGISTERS         = 0x1009,	//(uint uId, uint uThread, const DEBUGREGISTERS *pIn) -> bool. Not those of the FPU.
	SYS_DEBUG_LISTTHREADS          = 0x100A,	//(uint uId, DEBUGTHREAD *pOut, uint uMaxCount) -> count, also those that did not fit. The newest first.
	SYS_DEBUG_LISTMODULES          = 0x100B,	//(uint uId, DEBUGMODULE *pOut, uint uMaxCount) -> count, the application first, and then its libraries.
	//For looking into the system, see API/Diagnostics.h. Every process can do all of this: TightOS is a system to develop on.
	SYS_LOG_READ                   = 0x100C,	//(uint uLog, ui64 uFrom, char *pOut, uint uBytes, KERNELLOGINFO *pInfo) -> bytes. The log of the kernel, KERNELLOG_*. The
												//	bytes are counted from the start of the system: uFrom before the oldest one that is left reads from that.
	SYS_CRASH_LIST                 = 0x100D,	//(CRASHINFO *pOut, uint uMaxCount) -> how many there are, at most MAX_CRASHES. The processes that crashed, the newest first.
	SYS_CRASH_SETRESTART           = 0x100E,	//(uint uSeconds), restart this long after an error of the kernel itself. 0 stays at the blue screen, as at the start.
	SYS_CRASH_KERNEL               = 0x100F,	//(const char *sReason) Stops the system with the blue screen, for a test. Does not return.
	SYS_THREAD_LIST                = 0x1010,	//(THREADINFO *pOut, uint uMaxCount) -> count, also those that did not fit. All threads, those of the kernel too.
	SYS_THREAD_TRACE               = 0x1011,	//(uint uThread, ui64 *pOut, uint uMaxCount) -> count. Where the thread is, then the return addresses of its callers: first in
												//	the kernel, then in the process. It needs code that keeps rbp as the frame pointer, like all of TightOS.
	SYS_MODULE_LIST                = 0x1012,	//(uint uProcess, DEBUGMODULE *pOut, uint uMaxCount) -> count, the application first. Like SYS_DEBUG_LISTMODULES for any process.
	SYS_MEMORY_READ                = 0x1013,	//(uint uSpace, ui64 uAddress, void *pOut, uint uBytes) -> bytes, less if not all of it is there. The memory of a process,
												//	also while it runs, or MEMORYSPACE_*. At most DEBUG_MAX_DATA.
	SYS_MEMORY_WRITE               = 0x1014,	//(uint uSpace, ui64 uAddress, const void *pIn, uint uBytes) -> bool
	SYS_PCI_LIST                   = 0x1015,	//(PCIINFO *pOut, uint uMaxCount) -> count, also those that did not fit.
	SYS_HARDWARE_READ              = 0x1016,	//(uint uWhat, uint uAddress, ui64 *pOut) -> bool, HARDWARE_*. False if there is nothing like that.
	SYS_HARDWARE_WRITE             = 0x1017,	//(uint uWhat, uint uAddress, ui64 uValue) -> bool
	SYS_NET_LIST                   = 0x1018,	//(NETCONNECTIONINFO *pOut, uint uMaxCount) -> count, also those that did not fit: TCP and UDP of all processes.
	SYS_DEBUG_ATTACH               = 0x1019,	//(uint uProcess) -> id like that of SYS_DEBUG_EXPECT, 0 if it is debugged already, ends, or is this one. It goes on until
												//	SYS_DEBUG_BREAK, and is not terminated when this process exits.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Wi-Fi: 0x11xx.
	//Wi-Fi. None of these waits, SYS_WIFI_GETSTATUS tells what becomes of it.
	SYS_WIFI_GETSTATUS             = 0x1101,	//(WIFISTATUS *pOut) -> bool, false if there is no adapter for Wi-Fi.
	SYS_WIFI_SEARCH                = 0x1102,	//() -> bool. Looks for all networks, which takes about 3 seconds. A connection stays.
	SYS_WIFI_LIST                  = 0x1103,	//(WIFINETWORK *pOut, uint uMaxCount) -> count, also those that did not fit. What was found, the strongest first.
	SYS_WIFI_CONNECT               = 0x1104,	//(const WIFICONNECT *pIn) -> bool, false if the password can not be one, or there is no adapter. It is tried until
												//	SYS_WIFI_DISCONNECT, or until the password was wrong.
	SYS_WIFI_DISCONNECT            = 0x1105,	//() -> bool. The system does not join another network by itself until its next start, or the adapter is plugged in again.
	SYS_WIFI_FORGET                = 0x1106,	//(const char *sName) -> bool. Removes a saved network. False if there was none.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Physical disks: 0x20xx.
	SYS_ATA_GETCHANNELCOUNT        = 0x2001,	//() -> count
	SYS_ATA_GETCHANNEL             = 0x2002,	//(ushort uChannel, SYSCHANNELINFO *pOut) -> bool
	SYS_ATA_GETDISK                = 0x2003,	//(ushort uChannel, ushort uDisk, ATADISKINFO *pOut) -> bool
	SYS_ATA_ZEROSECTORS            = 0x2004,	//(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount) -> bool, uCount <= 255. Disks have
												//	at most 2^32 sectors of 512 bytes: 2 TB.
	SYS_ATA_DEBUG                  = 0x2005,	//()
	SYS_ATA_READSECTORS            = 0x2006,	//(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, void *pOut) -> bool.
												//	uCount is at most ATA_RAW_SECTORS, sectors have 512 bytes.
	SYS_ATA_WRITESECTORS           = 0x2007,	//(ushort uChannel, ushort uDisk, uint uStartSector, uint uCount, const void *pData) ->
												//	bool. The same limits. The disk loses its drive letter until SYS_ATA_RESCAN. Not for the disk that TightOS
												//	started from.
	SYS_ATA_RESCAN                 = 0x2008,	//(ushort uChannel, ushort uDisk) -> bool. Looks for a file system on the disk again.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//File systems: 0x21xx.
	SYS_SFS_GETDISK                = 0x2101,	//(const char *sPath, SYSSFSDISKINFO *pOut) -> bool
	SYS_SFS_FORMATSTEP             = 0x2102,	//(ushort uChannel, ushort uDisk, uint uStep, uint *uTotalSteps) -> bool
												//	Call with uStep from 0 to (uTotalSteps - 1) to format a disk.
	SYS_SFS_GETFREE                = 0x2103,	//(const char *sPath, ui64 *uBytes) -> bool, free space on the disk
	SYS_SFS_GETERROR               = 0x2104,	//() -> SFSERROR_*, the reason that the last of the calls below failed
	SYS_SFS_LISTDISKS              = 0x2105,	//(SYSDISKINFO *pOut, uint uMaxCount) -> count, all disks with a letter, by letter
	SYS_SFS_WRITEBOOT              = 0x2106,	//(const char *sPath, const void *pCode, uint uBytes, bool bUefi) -> bool, writes the boot loader
												//	"boot\diskboot.bin" to the disk of the path, so that the BIOS can start TightOS from it. With bUefi, it is
												//	"boot\efiboot.bin" for a PC with UEFI. SFSERROR_DISK_FULL if formatting has not left room for that,
												//	which 0 bytes only ask.
	SYS_SFS_READBLOCKS             = 0x2107,	//(const char *sPath, uint uBlock, uint uCount, void *pOut) -> bool, blocks of the disk as they are,
												//	see "Common/SFSFormat.H". At most SFS_MAX_READ_BLOCKS. Block 0 has the size of a block.
	SYS_SFS_GETCHANGES             = 0x2108,	//(const char *sPath) -> a number that changes when anything is written to the disk
	SYS_SFS_REPAIR                 = 0x2109,	//(const char *sPath, SFSREPAIR *pInOut) -> bool, changes the map, a directory entry or a block of a disk
												//	directly, see "Common/SFSFormat.H". Refused while a file on the disk is open.
	SYS_SFS_RECOVER                = 0x210A,	//(ushort uChannel, ushort uDisk, bool bWrite) -> bool. Makes the superblock of a disk again, from what
												//	else is on it. Without bWrite, only says if a disk without a letter needs it and if it can be done.
	SYS_SFS_MOVE                   = 0x210B,	//(const char *sPath, SFSMOVE *pInOut) -> bool, moves blocks of a file or directory to free ones,
												//	see "SFSFormat.H"
	SYS_SFS_SYNC                   = 0x210C,	//(const char *sPath) -> bool, writes what the write cache has of the disk of the path to it, or of
												//	all disks with NULL or "". False if a disk could not be written.
	SYS_SFS_GETCACHE               = 0x210D,	//(SYSIOCACHEINFO *pOut), the settings of the write cache, and what it does
	SYS_SFS_SETCACHE               = 0x210E,	//(const SYSIOCACHESETTINGS *pIn) -> bool, writes what it has, and uses the new settings. False with
												//	SFSERROR_NO_MEMORY if there is not enough, and then the cache is off.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//Files and directories: 0x22xx.
	//Files and directories. Paths look like "C:\Folder\File.txt", and always start at the root directory.
	SYS_FILE_OPEN                  = 0x2201,	//(const char *sPath, uint uMode) -> handle, or 0 if it failed
	SYS_FILE_CLOSE                 = 0x2202,	//(uint uHandle) -> bool
	SYS_FILE_READ                  = 0x2203,	//(uint uHandle, void *pOut, uint uBytes) -> bytes read, 0 at the end of the file, or FILE_ERROR
	SYS_FILE_WRITE                 = 0x2204,	//(uint uHandle, const void *pIn, uint uBytes) -> bytes written, less than uBytes if it failed
	SYS_FILE_SEEK                  = 0x2205,	//(uint uHandle, ui64 uPosition) -> bool, not past the end of the file
	SYS_FILE_SETSIZE               = 0x2206,	//(uint uHandle, ui64 uSize) -> bool, makes an open file smaller. Needs FILE_WRITE.
	SYS_FILE_GETINFO               = 0x2207,	//(const char *sPath, SYSFILEINFO *pOut) -> bool, also for directories
	SYS_FILE_DELETE                = 0x2208,	//(const char *sPath) -> bool
	SYS_DIR_CREATE                 = 0x2209,	//(const char *sPath) -> bool
	SYS_DIR_DELETE                 = 0x220A,	//(const char *sPath) -> bool, only if it is empty
	SYS_FILE_RENAME                = 0x220B,	//(const char *sFrom, const char *sTo) -> bool, renames or moves a file or directory
												//	Only on the same disk, and never into a file that exists.
	SYS_FILE_SETTIME               = 0x220C,	//(const char *sPath, const SYSFILETIME *pModified) -> bool, when a file or directory was changed
	SYS_FILE_SETATTRIBUTES         = 0x220D,	//(const char *sPath, uint uAttributes) -> bool, those of FILEATTRIB_CHANGEABLE. The others stay as they are.
	SYS_FILE_GETSIZE               = 0x220E,	//(uint uHandle) -> ui64, the size of the open file, also after another handle changed it, or
												//	FILE_NO_SIZE
	SYS_FILE_LOCK                  = 0x220F,	//(uint uHandle, ui64 uStart, ui64 uLength, uint uMode, uint uTimeout) -> bool. Locks bytes uStart to
												//	uStart + uLength - 1, or unlocks them with FILE_LOCK_NONE. When another handle has a lock there that
												//	does not allow it, waits until that one is gone, at most uTimeout milliseconds (0 never waits,
												//	WAIT_FOREVER until then). False with SFSERROR_LOCKED when the time ran out, or when CTRL+C stopped the
												//	wait. A lock can be past the end of the file.
	SYS_FILE_SYNC                  = 0x2210,	//(uint uHandle) -> bool, what was written to the file, and everything else of its disk, is on the
												//	disk when it returns. Without it, the write cache can keep it up to SYSIOCACHESETTINGS.uFlushAfter.
	SYS_FILE_WAITUNLOCK            = 0x2211,	//(uint uTimeout) -> bool, waits until any handle gives back a lock, or closes with one. False if the
												//	time ran out first. For waiting on several locks at once, then trying them again.
	SYS_DIR_READ                   = 0x2212,	//(const char *sPath, uint *uPosition, SYSFILEINFO *pOut, uint uMaxCount) -> count, 0 at the end
												//	Start with *uPosition = 0, the kernel updates it. Returns FILE_ERROR if it failed.

	SYS_FILE_WATCH                 = 0x2213,	//(const char *sPath, uint uFlags) -> handle, or 0 if it failed: of a channel on which the kernel
												//	sends a SYSFILEEVENT for every change of the directory, only as long as its name. FILEWATCH_SUBTREE
												//	for everything below it too. SYS_CHANNEL_RECEIVE and SYS_CHANNEL_WAIT, closed with SYS_HANDLE_CLOSE.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//The network: 0x30xx.
	//Network: TCP/IP over the first network card that is found. An IP address is a uint with its 4 numbers as the bytes
	//	in memory order, so 10.0.0.1 is 0x0100000A. Ports are normal numbers. A timeout is in milliseconds, and every
	//	wait also stops when CTRL+C is pressed. Connections are closed when the process that opened them exits.
	SYS_NET_GETINFO                = 0x3001,	//(SYSNETINFO *pOut) -> bool, false if there is no network card
	SYS_NET_CONFIGURE              = 0x3002,	//(const SYSNETINFO *pIn) -> bool, sets uIp, uMask, uGateway and uDns
												//	With uIp 0, asks DHCP and waits up to 10 seconds for an address. False if none came.
												//	uDns is then used instead of the DNS servers of DHCP, if it has any.
	SYS_NET_PING                   = 0x3003,	//(uint uIp, uint uTimeout, uint uSequence) -> round trip in milliseconds, or NET_TIMEOUT
	SYS_NET_RESOLVE                = 0x3004,	//(const char *sName, uint *pIp) -> bool, a name like "example.com", or "10.0.0.1"
	SYS_NET_CONNECT                = 0x3005,	//(uint uIp, uint uPort, uint uTimeout, uint uFlags) -> handle of a TCP connection, 0 if it failed. With
												//	NET_NOWAIT it does not wait for the answer: SYS_NET_POLL says when it can send, or that it failed.
	SYS_NET_LISTEN                 = 0x3006,	//(uint uPort) -> handle that waits for TCP connections, 0 if it failed. Port 0 picks a free one, which
												//	SYS_NET_GETPEER tells.
	SYS_NET_ACCEPT                 = 0x3007,	//(uint uHandle, uint uTimeout) -> handle of the next connection, 0 if none came in time
	SYS_NET_SEND                   = 0x3008,	//(uint uHandle, const void *pIn, uint uBytes, uint uFlags) -> uBytes, or NET_ERROR. With NET_NOWAIT:
												//	what there was room for, which can be less, or NET_TIMEOUT if there was none.
												//	Returns when the data is in the send buffer, which can mean waiting for the other side.
	SYS_NET_RECEIVE                = 0x3009,	//(uint uHandle, void *pOut, uint uMaxBytes, uint uTimeout) -> bytes, 0 when the other side
												//	has closed the connection and everything was read, NET_TIMEOUT or NET_ERROR
	SYS_NET_CLOSE                  = 0x300A,	//(uint uHandle) -> bool, sends what is left and closes the connection, does not wait
	SYS_NET_GETPEER                = 0x300B,	//(uint uHandle, SYSNETPEER *pOut) -> bool, both ends of a connection
												//	For UDP: the local port, and where the last datagram came from.
	SYS_NET_UDP_OPEN               = 0x300C,	//(uint uPort) -> handle for UDP on this local port, 0 picks a free one. 0 if it failed.
												//	SYS_NET_CLOSE closes it.
	SYS_NET_UDP_SEND               = 0x300D,	//(uint uHandle, uint uIp, uint uPort, const void *pIn, uint uBytes) -> uBytes, NET_TIMEOUT
												//	if the receiver was not found, or NET_ERROR. At most NET_UDP_MAX_DATA bytes.
	SYS_NET_UDP_RECEIVE            = 0x300E,	//(uint uHandle, void *pOut, uint uMaxBytes, uint uTimeout, SYSNETPEER *pFrom) -> bytes of
												//	one datagram, cut off at uMaxBytes, or NET_TIMEOUT / NET_ERROR. pFrom can be NULL.

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//The network, without its lock: 0x31xx.
	SYS_NET_POLL                   = 0x3101,	//(NETPOLL *pItems, uint uCount, uint uTimeout) -> how many have something in uReady, 0 when the time is up
												//	or CTRL+C came. Waits for any of them. NET_ERROR for more than NETPOLL_MAX, or without memory.
	SYS_NET_SHUTDOWN               = 0x3102,	//(uint uHandle) -> bool. Nothing more is sent on this connection: the other side gets what is left and then
												//	the end. It can still be read from.
};

#define POWER_BATTERY			1u		//There is one: uPercent, uMinutes and POWER_CHARGING are about it.
#define POWER_MAINS				2u		//It runs from the mains.
#define POWER_CHARGING			4u
#define POWER_LID				8u		//There is a lid.
#define POWER_LID_CLOSED		16u
#define POWER_BRIGHTNESS		32u		//uBrightness is known, and can be set.
#define POWER_DIMMEST			5u		//Percent: below that the screen can not be read.

typedef struct _tag_Power_Info {
	unsigned int uFlags;		//POWER_*
	unsigned int uPercent;		//Charge of the battery, 0 to 100.
	unsigned int uMinutes;		//Until it is empty, or full when it charges. 0 if the firmware does not say.
	unsigned int uBrightness;	//0 to 100.
	uint uReserved[4];
} SYSPOWERINFO;

#define CHANNEL_MAX_BYTES		65536u		//Of one message.
#define CHANNEL_MAX_HANDLES		64u			//In one message.
#define CHANNEL_MAX_QUEUED		1048576u	//Bytes that were not received yet, of one end.
#define CHANNEL_MAX_MESSAGES	1024u		//Messages that were not received yet, of one end.
#define CHANNEL_MAX_WAIT		64u			//Channels of one SYS_CHANNEL_WAIT.
#define CHANNEL_WAIT_NONE		0xFFFFFFFFu
#define HANDLE_MAX_OWNED		4096u		//Of one process, that it can create.
#define SHARED_MAX_BYTES		0x40000000ull	//1 GB.

//CHANNEL_*, of SYS_CHANNEL_SEND and RECEIVE.
#define CHANNEL_OK				0
#define CHANNEL_CLOSED			1	//The other end is closed. SYS_CHANNEL_RECEIVE first gets what was sent before.
#define CHANNEL_TIMEOUT			2
#define CHANNEL_TOO_SMALL		3	//The message does not fit, and stays. uBytes and uHandles are what it needs.
#define CHANNEL_INVALID			4	//Not a channel of this process, a handle that can not be sent, or too much.
#define CHANNEL_NO_MEMORY		5

typedef struct _tag_Channel_Message {
	void *pData;
	uint uBytes;		//To send. To receive: the room, and then what came.
	uint *pHandles;		//Can be NULL without handles.
	uint uHandles;		//Like uBytes.
	uint uReserved[2];
} CHANNELMESSAGE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The memory of a process. Physical memory is mapped below PROCESS_IMAGE_ADDRESS, for the kernel.

#define MEMORY_PAGE_SIZE		4096u
//What a process can do with a page, see SYS_MEM_COMMIT. Code can run from every page that can be read.
#define MEMORYACCESS_NONE		0
#define MEMORYACCESS_READ		1
#define MEMORYACCESS_WRITE		2	//And read.

#define PROCESS_IMAGE_ADDRESS	0x8000000000ull	//512 GB. The application. Must match link.ld of the application.
#define PROCESS_LIMIT_ADDRESS	0x8010000000ull	//The stack is right below this address.
#define PROCESS_STACK_SIZE		0x00010000u	//What the stack of the first thread starts with.
#define PROCESS_STACK_MAX		0x00800000u	//It grows when it is used, up to this. Other threads have the stack they were given.
#define PROCESS_LIBRARY_ADDRESS	PROCESS_LIMIT_ADDRESS	//The libraries. Code can only reach what is at most 2 GB away.
#define PROCESS_LIBRARY_LIMIT	0x8070000000ull
#define PROCESS_HEAP_ADDRESS	0x8080000000ull
#define PROCESS_HEAP_LIMIT		0xA000000000ull
#define PROCESS_MEMORY_ADDRESS	PROCESS_HEAP_LIMIT	//What a process reserves itself, see SYS_MEM_RESERVE: 128 GB of addresses.
#define PROCESS_MEMORY_LIMIT	0xC000000000ull
#define PROCESS_FORMS_ADDRESS	PROCESS_MEMORY_LIMIT	//The pixels of its forms, see SYS_FORM_GETPIXELS.
#define PROCESS_FORMS_LIMIT		0x10000000000ull

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The files of applications and libraries are ELF files, see Elf.h.
#define BINARY_MAX_LIBRARIES	32			//In one process.
#define LIBRARY_NAME_SIZE		32			//Including the terminating null.
#define APPLICATION_EXTENSION	".bxe" //Binary executable: the applications of TightOS.
#define APPS_DIRECTORY			"Apps" //It is in PATH. One with forms, or with directories of its own, has a directory with its name in there, with everything that it keeps.
//What the setup of Visual Dev installs: it, the compilers and clangd, and the SDK.
#define VISUALDEV_DIRECTORY		APPS_DIRECTORY "\\VisualDev"
#define DEVELOPMENT_DIRECTORY	VISUALDEV_DIRECTORY "\\Development"
#define SERVICES_DIRECTORY		"Services" //The same for what runs in the background, like servers. It is in PATH too.
#define BATCH_EXTENSION			".BAT" //Commands for the shell.
#define LIBRARY_EXTENSION		".BXL" //Binary executable library.
#define LIBRARY_DIRECTORY		"System\\Libraries"
#define PROCESS_MAX_ARGUMENTS	(1024 * 1024)	//Including the terminating null. Too much for a stack: GetArguments() returns as much as there is.
#define APPLICATION_MAX_PATH	512	//Including the terminating null, for paths and the current directory.
#define ENV_MAX_SIZE			(32 * 1024)	//All the variables of a process together, as "NAME=value" and a null for each. Rather large for a stack: see GetEnv().
#define ENV_MAX_NAME			32		//Including the terminating null.

enum PROCESSRESULT {
	PROCESS_EXITED = 0,
	PROCESS_CRASHED,			//The kernel has already displayed why.

	//The process was not started:
	PROCESS_FILE_ERROR,			//See SYS_SFS_GETERROR.
	PROCESS_INVALID,			//The file is not an application, or it is damaged.
	PROCESS_TOO_OLD,			//It was built for an older Major version of TightOS: it has to be built again. See Version.h.
	PROCESS_TOO_NEW,			//It was built for a newer TightOS, see SYS_PROCESS_GETFAILEDVERSION.
	PROCESS_NO_MEMORY,

	PROCESS_KILLED,				//SYS_PROCESS_KILL ended it.
	PROCESS_RUNNING,			//SYS_PROCESS_WAIT: it has not ended yet.
	PROCESS_NOT_FOUND,			//SYS_PROCESS_WAIT and SYS_PROCESS_KILL: there is no process with that id.
	PROCESS_NO_LIBRARY,			//A library that it uses is missing, see SYS_LIBRARY_GETFAILED.
	PROCESS_WRONG_LIBRARY,		//It was built with another version of a library, or the library is damaged.
	PROCESS_LONG_ARGUMENTS,		//They are longer than PROCESS_MAX_ARGUMENTS.
	PROCESS_NO_DIRECTORY		//The directory that it should start in is not there.
};

enum WAITONRESULT {
	WAITON_WOKEN = 0,			//Or the value was not uExpected anymore.
	WAITON_TIMEOUT,
	WAITON_INTERRUPTED			//CTRL+C, or the process is exiting.
};

#define PROCESSINFO_PATH		APPLICATION_MAX_PATH	//Of the path in the lists of processes and crashes.

typedef struct _tag_Library_Info {
	char sName[LIBRARY_NAME_SIZE];	//The name of its file, like "FORMS.BXL". There can be two with one name, after the file was replaced.
	uintptr_t uAddress;			//The same in every process.
	uint uSharedBytes;			//In memory once, for all processes.
	uint uPrivateBytes;			//In memory for each process.
	uint uProcesses;			//That use it.
	uint uReserved[2];
} LIBRARYINFO, *LPLIBRARYINFO;

//Drivers are files like "C:\System\Drivers\E1000.bxd". The kernel loads those that the PC has a device for when it starts.
#define DRIVER_EXTENSION		".bxd" //Binary executable driver.
#define DRIVER_DIRECTORY		"System\\Drivers"
#define DRIVER_NAME_SIZE		32
#define DRIVER_TITLE_SIZE		48

#define DRIVERKIND_NETWORK		1
#define DRIVERKIND_SOUND		2
#define DRIVERKIND_MOUSE		3	//The pointer of the system that a virtual machine runs on.
#define DRIVERKIND_WIFI			4

#define DRIVERSTATE_UNUSED		0	//There is no device for it, or another driver of the same kind works.
#define DRIVERSTATE_STARTED		1
#define DRIVERSTATE_FAILED		2	//It was loaded, but its device did not work.
#define DRIVERSTATE_INVALID		3	//It could not be loaded: a damaged file, or one for another version of the kernel.

typedef struct _tag_Driver_List_Item {
	char sName[DRIVER_NAME_SIZE];	//The name of its file.
	char sTitle[DRIVER_TITLE_SIZE];	//What it is for.
	uint uKind;					//DRIVERKIND_*, 0 if it is not known.
	uint uState;				//DRIVERSTATE_*
	uintptr_t uAddress;			//In the memory of the kernel, 0 if it was not loaded.
	uint uBytes;
	uint uReserved[2];
} DRIVERLISTITEM, *LPDRIVERLISTITEM;

enum PROCESSSTATE {
	PROCESSSTATE_RUNNING = 0,	//A thread of it is on a CPU.
	PROCESSSTATE_READY,			//It wants a CPU and has not got one: they are all busy.
	PROCESSSTATE_IDLE			//It does not want one: it waits for input, the network, a disk, time, or a process that it runs.
};

//PROCESSINFO::uConsoleFlags
#define PROCESSCONSOLE_ATTACHABLE	0x1		//SYS_CONSOLE_ATTACH works for it.
#define PROCESSCONSOLE_GRAPHICS		0x2		//It is in graphics mode.
#define PROCESSCONSOLE_ELSEWHERE	0x4		//Another system displays it, or its text goes into a pipe.

typedef struct _tag_Process_Info {
	uint uId;
	uint uParentId;				//The process that started it, 0 for the kernel.

	uint uState;				//PROCESSSTATE_*
	uint uCpu;					//The CPU that runs it, or ran it last. 0 is the first one.
	ui64 uCpuTime;				//Milliseconds it has run, all of its threads together.
	uint uThreads;
	uint uReserved1;
	ui64 uMemory;				//Bytes of the process, its stack and its heap.
	char sPath[PROCESSINFO_PATH];
	uint uConsoleHost;			//The process that displays its console, see SYS_CONSOLE_START and SYS_CONSOLE_ATTACH. 0 for none.
	uint uConsoleFlags;			//PROCESSCONSOLE_*
	uint uReserved[2];
} PROCESSINFO;

typedef struct _tag_Cpu_Info {
	ui64 uTime;					//Milliseconds since boot, when this was read.
	ui64 uIdleTime;				//Milliseconds of them that the CPU had nothing to run.
	uint uReserved[2];
} SYSCPUINFO;

#define SYSINTERRUPT_CPUS		32

typedef struct _tag_Interrupt_Info {
	uint uVector;				//Its number for the CPU.
	int iIrq;					//0 to 15, or -1: it does not come from a line of a device.
	int iCpu;					//The CPU that gets it, or -1 for one that belongs to no single CPU.
	bool bPic;					//It comes from the old interrupt controller, which only reaches the first CPU.
	bool bCanMove;				//SYS_INTERRUPT_SETCPU works.
	char sName[24];				//Of the device.
	uint uCounts[SYSINTERRUPT_CPUS]; //How often each CPU got it since the start.
	uint uReserved[4];
} SYSINTERRUPTINFO;

#define CPUFEATURE_SSE2		1		//SSE and SSE2. The kernel keeps the registers of each thread.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Text colors:

#define BLACK		  0
#define BLUE  	      1
#define GREEN		  2
#define CYAN		  3
#define RED		      4
#define MAGENTA	      5
#define BROWN 	      6
#define LIGHTGRAY	  7
#define DARKGRAY	  8
#define LIGHTBLUE 	  9
#define LIGHTGREEN	  10
#define LIGHTCYAN	  11
#define PINK		  12
#define LIGHTMAGENTA  13
#define YELLOW	      14
#define WHITE		  15

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Memory:

typedef struct _tag_Memory_Physical_Information{ //In bytes.
    ui64 uBase;				//Below 640 KB.
    ui64 uExtended;			//Above 1 MB, without the holes that the PC has for its devices.
    ui64 uTotal;
    ui64 uShadow;
    ui64 uUnreserved;		//What the memory manager gives out, and uses itself.
} MEMORYPHYSICALINFO, *LPMEMORYPHYSICALINFO;

typedef struct _tag_Memory_Status_Information {
	ui64 uBytesTotal;
	ui64 uBytesUsed;
	ui64 uBytesFree;
} MEMORYSTATUSINFO, *LPMEMORYSTATUSINFO;

typedef struct _tag_Sys_Memory_Info {
	MEMORYPHYSICALINFO Physical;
	MEMORYSTATUSINFO Status;
	uint uPageCount;		//The total number of memory manager pages.
	uint uManagerPages;		//Pages used by the memory manager itself.
	uint uUsedPages;
	uint uPageSize;			//In bytes.
	uint uReserved[8];
} SYSMEMORYINFO, *LPSYSMEMORYINFO;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Screen:

//A character on a text screen, for SYS_SCREEN_READ, SYS_SCREEN_WRITE and SYS_CONSOLE_READ: the code point in the low bits, and its
//	colors in the high byte.
typedef uint SCREENCELL;

#define SCREENCELL_MAKE(uCharacter, uAttributes)	((SCREENCELL)(uCharacter) | ((SCREENCELL)(byte)(uAttributes) << 24))
#define SCREENCELL_CHARACTER(Cell)					((uint)((Cell) & 0x1FFFFF))
#define SCREENCELL_ATTRIBUTES(Cell)					((uint)((Cell) >> 24))	//As for SYS_SCREEN_SETATTRIB.

typedef struct _tag_Sys_Screen_Info {
	ushort uWidth;		//Number of text columns.
	ushort uHeight;		//Number of text lines.
	ushort uX;			//Cursor position.
	ushort uY;
	ushort uAttrib;		//Current text color.
	uint uPageBytes;	//Buffer size for SYS_SCREEN_READ and SYS_SCREEN_WRITE.
	uint uReserved[2];
} SYSSCREENINFO, *LPSYSSCREENINFO;

//A hosted console, see SYS_CONSOLE_START. Its lines are counted from the start, also those that scrolled off its screen,
//	of which the last CONSOLE_HISTORY_LINES are kept.
typedef struct _tag_Sys_Console_Info {
	ushort uWidth;		//Number of text columns.
	ushort uHeight;		//Number of text lines of its screen.
	ushort uX;			//Cursor position on its screen.
	ushort uY;
	uint uFirstLine;	//The oldest line that can still be read.
	uint uTopLine;		//The first line of its screen, the last one is uTopLine + uHeight - 1.
	bool bCursor;		//The cursor is displayed.
	bool bGraphics;		//A process on it uses graphics: it has the whole screen. SYS_PROCESS_SHOW goes back to it.
	uint uResult;		//PROCESS_RUNNING, or how the process exited: PROCESSRESULT.
	int iExitCode;		//Once it ended.
	uint uReserved[4];
} SYSCONSOLEINFO, *LPSYSCONSOLEINFO;

#define CONSOLE_HISTORY_LINES	500
#define CONSOLE_MAX_CELLS		(132 * 60)	//The largest console, in characters.

//For SYS_CONSOLE_START.
typedef struct _tag_Sys_Console_Start {
	ushort uWidth;		//The size of its screen, 0 for that of the first console, which can be as large as the screen. At most CONSOLE_MAX_CELLS together.
	ushort uHeight;
	bool bTextOnly;		//It is not on this system, like over the network: processes on it can not start graphics. The host
						//	gets no FORMEVENT_CONSOLE, use SYS_CONSOLE_WAIT.
	uint uReserved[4];
} SYSCONSOLESTART;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Keyboard:

typedef struct _tag_Key_Press {
	uint uCharacter;	//The code point that the key types, or 0 if there is none. Always 0 while Ctrl or Alt is down.
	ushort uKey;		//KEY_*
	ushort uModifiers;	//KEYMOD_* that were down.
} KEYPRESS, *LPKEYPRESS;

//For SYS_KBD_GETTEXT. With LINEINPUT_TAB it also returns when Tab is pressed, and has LINEINPUT_TABBED. The cursor is then at the start of the line.
//	The process can change the text, iLength and iPosition, and calls it again with the rest as it was: the user goes on with that line.
typedef struct _tag_Line_Input {
	uint uFlags;		//LINEINPUT_*
	int iLength;		//Of the text.
	int iPosition;		//Of the cursor in it.
	int iShown;			//How many characters are on the screen.
	int iBack;			//How many lines back in those that the kernel remembers.
	uint uReserved[2];
} LINEINPUT;

#define LINEINPUT_TAB		0x01
#define LINEINPUT_TABBED	0x02
#define LINEINPUT_BACK		0x04	//It was Shift+Tab.
#define LINEINPUT_INSERT	0x08	//Insert has been pressed.

//Which keys are down at this moment, for games: bit (uKey % 32) of uDown[uKey / 32]. See SYS_KBD_GETSTATE.
typedef struct _tag_Key_State {
	uint uDown[8];
} KEYSTATE;

#define KEYMOD_SHIFT	 0x0001
#define KEYMOD_CTRL		 0x0002
#define KEYMOD_ALT		 0x0004
#define KEYMOD_WIN		 0x0008	//A Windows key. On a desktop, keys with it are only for its owner, see FORMEVENT_SYSTEMKEY.

//The kernel does not pass on Shift, Ctrl, Alt and the lock keys themselves, and not CTRL+C (see SYS_KBD_GETBREAK and SYS_KBD_BREAKASKEY).
//	The numeric keypad types numbers. Without Num Lock, or with Shift, it has the arrows and the keys around them.
#define KEY_ESCAPE        1
#define KEY_BACKSPACE    14
#define KEY_TAB          15
#define KEY_RETURN       28 // Also on the numeric keypad.
#define KEY_SPACE        57

//Only in a KEYSTATE, never as a KEYPRESS, but see FORMEVENT_SYSTEMKEY. The right Ctrl and Alt have KEY_EXTENDED added.
#define KEY_LSHIFT       42
#define KEY_RSHIFT       54
#define KEY_CTRL         29
#define KEY_ALT          56
#define KEY_EXTENDED    128 // Added to the keys that the first PC did not have.

#define KEY_PRINTSCREEN 183
#define KEY_BREAK       198 // Pause, together with Ctrl.

//The Windows keys. Passed on when they are released without another key in between, both as KEY_LWIN. On a desktop, only its
//	owner gets it, as a FORMEVENT_SYSTEMKEY.
#define KEY_LWIN        219
#define KEY_RWIN        220

#define KEY_HOME        199
#define KEY_ARROWUP     200
#define KEY_PAGEUP      201
#define KEY_ARROWLEFT   203
#define KEY_ARROWRIGHT  205
#define KEY_END         207
#define KEY_ARROWDOWN   208
#define KEY_PAGEDOWN    209
#define KEY_INSERT      210
#define KEY_DELETE      211

#define KEY_0            11
#define KEY_1             2
#define KEY_2             3
#define KEY_3             4
#define KEY_4             5
#define KEY_5             6
#define KEY_6             7
#define KEY_7             8
#define KEY_8             9
#define KEY_9            10
#define KEY_MINUS        12
#define KEY_BRACKET_LEFT 26
#define KEY_BRACKET_RIGHT 27

#define KEY_F1           59
#define KEY_F2           60
#define KEY_F3           61
#define KEY_F4           62
#define KEY_F5           63
#define KEY_F6           64
#define KEY_F7           65
#define KEY_F8           66
#define KEY_F9           67
#define KEY_F10          68
#define KEY_F11          87
#define KEY_F12          88

#define KEY_A            30
#define KEY_B            48
#define KEY_C            46
#define KEY_D            32
#define KEY_E            18
#define KEY_F            33
#define KEY_G            34
#define KEY_H            35
#define KEY_I            23
#define KEY_J            36
#define KEY_K            37
#define KEY_L            38
#define KEY_M            50
#define KEY_N            49
#define KEY_O            24
#define KEY_P            25
#define KEY_Q            16
#define KEY_R            19
#define KEY_S            31
#define KEY_T            20
#define KEY_U            22
#define KEY_V            47
#define KEY_W            17
#define KEY_X            45
#define KEY_Y            21
#define KEY_Z            44

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Mouse:

#define MOUSEBUTTON_LEFT	0x0001
#define MOUSEBUTTON_RIGHT	0x0002
#define MOUSEBUTTON_MIDDLE	0x0004

typedef struct _tag_Mouse_Event {
	int iX;				//Position on the screen, in pixels.
	int iY;
	int iWheel;			//Number of steps since the previous event, negative is away from the user.
	ushort uButtons;	//MOUSEBUTTON_* that are down now.
	ushort uChanged;	//MOUSEBUTTON_* that have just been pressed or released. 0 if it only moved.
	ushort uModifiers;	//KEYMOD_* that were down, for Ctrl+click and Shift+click.
	ushort uReserved;
	uint uReserved2[2];
} MOUSEEVENT, *LPMOUSEEVENT;

//How far the mouse moved, in its own steps, also when the pointer could not go any further. See SYS_MOUSE_CAPTURE.
typedef struct _tag_Mouse_Motion {
	int iX;				//Positive is to the right.
	int iY;				//Positive is down.
	uint uReserved[2];
} MOUSEMOTION;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Graphics:

typedef struct _tag_Graphics_Mode {
	uint uWidth;		//In pixels.
	uint uHeight;
	uint uBitsPerPixel;	//Of the video card, the kernel converts the colors.
	uint uReserved[2];
} GRAPHICSMODE, *LPGRAPHICSMODE;

typedef struct _tag_Graphics_Image {
	const uint *pPixels;	//An image of the whole screen, line by line. Each pixel is 0x00RRGGBB.
	uint uX;				//The part of it to draw.
	uint uY;
	uint uWidth;
	uint uHeight;
	uint uReserved[2];
} GRAPHICSIMAGE, *LPGRAPHICSIMAGE;

//The font has 256 characters. Each one has a byte for every line, the highest bit is the pixel on the left.
#define GRAPHICS_FONT_WIDTH		8
#define GRAPHICS_FONT_HEIGHT	16
#define GRAPHICS_FONT_BYTES		(256 * GRAPHICS_FONT_HEIGHT)

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Desktops and forms:

#define FORM_TITLE_SIZE			128
#define FORM_ICON_SIZE			16		//Width and height, see SYS_FORM_SETICON.

//The shapes of the mouse pointer, see SYS_FORM_SETPOINTER.
#define POINTER_ARROW	0
#define POINTER_IBEAM	1		//For text.
#define POINTER_HAND	2		//For links.
#define POINTER_BUSY	3		//An hourglass: wait.
#define POINTER_WORKING	4		//Busy, but the arrow still works.
#define POINTER_SIZEWE	5		//Left and right: an edge, or a line between columns.
#define POINTER_SIZENS	6		//Up and down.
#define POINTER_SIZENWSE	7		//From top left to bottom right.
#define POINTER_SIZENESW	8		//From top right to bottom left.
#define POINTER_MOVE	9		//Moves something.
#define POINTER_NOTALLOWED	10		//It can not be dropped here.
#define POINTER_CROSS	11		//To point at a pixel.
#define POINTER_HELP	12		//What is this?
#define POINTER_UP		13		//An arrow that points up.
#define POINTER_PENCIL	14		//Draws freehand.
#define POINTER_FILL	15		//Fills an area.
#define POINTER_DROPPER	16		//Picks a color.
#define POINTER_ERASER	17		//Erases.
#define POINTER_GRAB	18		//An open hand: it can be dragged around.
#define POINTER_GRABBING	19		//A closed hand: it is dragged around.
#define POINTER_ZOOMIN	20		//A click zooms in.
#define POINTER_ZOOMOUT	21		//A click zooms out.
#define POINTER_SPLITCOLUMN	22		//The line between two columns, or an upright splitter.
#define POINTER_SPLITROW	23		//A level splitter.
#define POINTER_DRAGCOPY	24		//A drop copies.
#define POINTER_DRAGLINK	25		//A drop opens or refers to it.
#define POINTER_COUNT			26

//Flags of a form.
#define FORM_BOTTOM				0x0001	//Always below the others, like the background of Desktop.
#define FORM_TOPMOST			0x0002	//Always above the others, like the taskbar.
#define FORM_NOTASKBAR			0x0004	//Not displayed on the taskbar, for dialogs and menus.
#define FORM_NOACTIVATE			0x0008	//A click does not take the keys from the active form, like the taskbar.
#define FORM_NOMOUSE			0x0010	//The mouse goes to what is below it, like for a text that follows the pointer.
#define FORM_NOMAXIMIZE			0x0020	//Its size can not be changed: it can not be maximized or docked.

//States of a form. Only normal and maximized ones can be seen.
#define FORMSTATE_HIDDEN		0
#define FORMSTATE_NORMAL		1
#define FORMSTATE_MINIMIZED		2
#define FORMSTATE_MAXIMIZED		3
//Docked: a half of the work area, or a quarter. As with FORMSTATE_MAXIMIZED, its process gives it these bounds.
#define FORMSTATE_LEFT			4
#define FORMSTATE_RIGHT			5
#define FORMSTATE_TOPLEFT		6
#define FORMSTATE_TOPRIGHT		7
#define FORMSTATE_BOTTOMLEFT	8
#define FORMSTATE_BOTTOMRIGHT	9

typedef struct _tag_Desktop_Info {
	uint uWidth;		//Of the screen, in pixels.
	uint uHeight;
	uint uOwnerId;		//The process that created it.
	int iWorkX;			//The work area: what a maximized form gets, see SYS_DESKTOP_SETWORKAREA.
	int iWorkY;
	uint uWorkWidth;
	uint uWorkHeight;
	uint uReserved[4];
} SYSDESKTOPINFO, *LPSYSDESKTOPINFO;

typedef struct _tag_Form_Create {
	int iX;				//On the screen.
	int iY;
	uint uWidth;		//At least 1.
	uint uHeight;
	uint uFlags;		//FORM_*
	char sTitle[FORM_TITLE_SIZE];
	uint uReserved[4];
} FORMCREATE, *LPFORMCREATE;

typedef struct _tag_Form_Info {
	uint uForm;			//Its handle.
	uint uProcessId;	//The process it belongs to.
	int iX;
	int iY;
	uint uWidth;
	uint uHeight;
	uint uFlags;		//FORM_*
	uint uState;		//FORMSTATE_*
	uint uIcon;			//Another number after each SYS_FORM_SETICON, 0 if it has none.
	bool bActive;		//It gets the keys.
	char sTitle[FORM_TITLE_SIZE];
	uint uTray;			//Another number after each SYS_FORM_SETTRAY, 0 if it has no icon beside the clock.
	uint uReserved[3];
} SYSFORMINFO, *LPSYSFORMINFO;

#define FORMEVENT_MOUSE			1	//Mouse is valid. Its position is relative to the form.
#define FORMEVENT_MOUSELEAVE	2	//The pointer has left the form.
#define FORMEVENT_KEY			3	//Key is valid.
#define FORMEVENT_ACTIVATED		4	//It gets the keys now.
#define FORMEVENT_DEACTIVATED	5
#define FORMEVENT_STATE			6	//The owner of the desktop changed its state, uData is the new one.
#define FORMEVENT_DESKTOP		7	//Only for the owner of the desktop: a form was created, closed, changed its title
									//	or state, or was activated. uForm is that form, see SYS_DESKTOP_LIST.
#define FORMEVENT_CONSOLE		8	//A console that this process hosts changed, uData is the id of its process.
#define FORMEVENT_SYSTEMKEY		9	//Only for the owner of the desktop: a key that is not for the active form, whichever that is. Key is valid:
									//	KEY_LWIN for the Windows key alone, every key with KEYMOD_WIN, KEY_PRINTSCREEN, Ctrl+Shift+Esc and
									//	Alt+Tab. After Alt+Tab all keys come here until Alt is released, which is a KEY_ALT.
#define FORMEVENT_CLOSE			10	//The system shuts down, and terminates its process if the form does not close soon. Or see SYS_FORM_REQUESTCLOSE.
#define FORMEVENT_SCREENSIZE	11	//The desktop has another size, see SYS_DESKTOP_GETINFO. The form is where it was, which can be off the screen.
#define FORMEVENT_PREFERENCES	12	//The user changed the preferences or the theme. Once for each process, uForm is any form of it.
//See SYS_DRAG_START. uData is the id of the drag. For the first two, Mouse is valid, with the button that drags as its uChanged.
#define FORMEVENT_DRAG			13	//Files are dragged over it.
#define FORMEVENT_DROP			14	//The button was released there.
#define FORMEVENT_DRAGLEAVE		15	//They are not over it any more, or Esc was pressed.
#define FORMEVENT_DRAGEND		16	//For the form that the drag started from: it is over.
#define FORMEVENT_POWER			18	//The battery, lid or brightness changed, see SYS_POWER_GETINFO. Once for each process, like PREFERENCES.
#define FORMEVENT_DESCRIBE		17	//Somebody wants to know what is on it: SYS_FORM_ANSWER with uData as the id.
#define FORMEVENT_TRAY			19	//Its icon beside the clock was clicked: uData is TRAY_*, iScreenX and iScreenY are where.

#define TRAY_CLICK			1
#define TRAY_DOUBLECLICK	2
#define TRAY_MENU			3		//The right button: the time to display a menu there.

//An icon beside the clock, see SYS_FORM_SETTRAY.
typedef struct _tag_Tray_Icon {
	uint uPixels[FORM_ICON_SIZE * FORM_ICON_SIZE];	//0xAARRGGBB.
	char sText[FORM_TITLE_SIZE];					//What it displays when the mouse is over it.
} SYSTRAYICON, *LPSYSTRAYICON;

typedef struct _tag_Form_Event {
	uint uType;			//FORMEVENT_*
	uint uForm;			//The form it is for.
	uint uData;
	MOUSEEVENT Mouse;	//The position in the form.
	int iScreenX;		//And on the screen, for moving a form: an event can be older than the last move.
	int iScreenY;
	KEYPRESS Key;
	uint uReserved[4];
} FORMEVENT, *LPFORMEVENT;

//For SYS_FORM_SETPREVIEW, on the desktop.
typedef struct _tag_Form_Preview {
	int iX;
	int iY;
	uint uWidth;
	uint uHeight;
	uint uColor;		//0x00RRGGBB. What is below it can still be seen.
	uint uReserved[2];
} FORMPREVIEW;

//For CLIPBOARD_PICTURE. uWidth * uHeight pixels of 0xAARRGGBB follow, line by line.
typedef struct _tag_Clip_Picture {
	uint uWidth;
	uint uHeight;
} CLIPPICTURE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//The screen for another system:

#define SCREEN_MAX_SIZE			4096	//Width and height, in pixels.
#define SCREEN_MIN_SIZE			200		//The least that SYS_REMOTE_SETSIZE takes.
#define SCREEN_TILE_WIDTH		64
#define SCREEN_TILE_HEIGHT		60
#define SCREEN_TILE_WORDS		138		//A bit for each tile of the largest screen: 64 * 69.
#define SCREEN_TEXT_BYTES		(CONSOLE_MAX_CELLS * sizeof(SCREENCELL))
#define SCREEN_NO_CURSOR		0xFFFFFFFFu

typedef struct _tag_Sys_Screen_State {
	uint uWidth;		//In pixels, or in characters in text mode.
	uint uHeight;
	bool bText;			//Text mode: pText has all characters, a line at a time. The low byte is the character, the high one its colors.
	bool bPointer;		//The pointer of the mouse can be seen, in graphics mode. It is not in the pixels.
	uint uCursor;		//In text mode: the character with the cursor, or SCREEN_NO_CURSOR.
	uint uTiles[SCREEN_TILE_WORDS];	//In graphics mode: a bit for each tile that has changed, bit (n % 32) of uTiles[n / 32]. A row at a time, from the
									//	top left. The last ones of a row and a column can be smaller.
	uint uPointerShape;	//POINTER_* of the pointer of the mouse, in graphics mode. Its picture is that of SYS_REMOTE_POINTER.
	uint uReserved[3];
} SYSSCREENSTATE, *LPSYSSCREENSTATE;

#define SCREEN_POINTER_SIZE		32		//The largest width and height of the picture of the pointer.

typedef struct _tag_Sys_Pointer_Image {
	uint uWidth;
	uint uHeight;
	uint uHotX;			//The pixel that points.
	uint uHotY;
	uint uPixels[SCREEN_POINTER_SIZE * SCREEN_POINTER_SIZE];	//0xAARRGGBB, line by line, uWidth in each.
	uint uReserved[4];
} SYSPOINTERIMAGE;

#define SCREENINPUT_KEY			1	//uKey is a KEY_*, also Shift and the others, and bDown. When it repeats, it is down again.
#define SCREENINPUT_CHARACTER	2	//uKey is a character that was typed without a key.
#define SCREENINPUT_MOUSE		3	//iX, iY, uButtons and iWheel.
#define SCREENINPUT_LOCKS		4	//uKey is SCREENLOCK_* of the locks that are on. All keys are released.

#define SCREENLOCK_NUM			0x0001
#define SCREENLOCK_CAPS			0x0002

typedef struct _tag_Screen_Input {
	uint uType;			//SCREENINPUT_*
	uint uKey;
	bool bDown;
	int iX;				//In pixels of the screen.
	int iY;
	uint uButtons;		//MOUSEBUTTON_* that are down now.
	int iWheel;			//Steps, down is positive.
	uint uReserved[4];
} SCREENINPUT, *LPSCREENINPUT;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Sound:

#define SOUND_RATE				44100u		//Frames in a second. That of most files, and the Remote Desktop Connection plays others too slowly.
#define SOUND_CHANNELS			2u			//Left and right, a short each.
#define SOUND_FRAME_BYTES		(SOUND_CHANNELS * sizeof(short))
#define SOUND_MAX_BUFFER		(5 * SOUND_RATE)
#define SOUND_FRAMES(uTime)		((uTime) * (SOUND_RATE / 100) / 10)	//In that many milliseconds.
#define SOUND_MAX_STREAMS		64u
#define SOUND_MAX_VOLUME		100u		//As loud as the samples are.
#define SOUND_ERROR				0xFFFFFFFFu

#define SOUNDLISTEN_STOP		0
#define SOUNDLISTEN_ALONE		1	//The sound is heard where this process sends it, and the sound card is silent.
#define SOUNDLISTEN_TOO			2	//The sound card plays it as well.

#define SOUNDCONTROL_VOLUME		1	//uValue is 0 to SOUND_MAX_VOLUME.
#define SOUNDCONTROL_PAUSE		2	//uValue is 1 to stop for now, 0 to go on.
#define SOUNDCONTROL_CLEAR		3	//Forgets what was not played yet.

#define SOUND_CARD_NAME_SIZE	48

typedef struct _tag_Sys_Sound_State {
	uint uVolume;
	bool bMuted;
	uint uStreams;		//Of all processes.
	uint uListener;		//The process that listens, 0 for none.
	char sCard[SOUND_CARD_NAME_SIZE];	//The sound card, "" if there is none that TightOS has a driver for.
	uint uReserved[4];
} SYSSOUNDSTATE, *LPSYSSOUNDSTATE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Time:

typedef struct SystemTime_Tag{
	int Hour;
	int Minute;
	int Second;
} SystemTime;

typedef struct SystemDate_Tag{
	int Year;
	int Month;
	int Date;
	int Day;	//0 = Sunday.
} SystemDate;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Serial ports:

#define SERIAL_PORTS			2	//COM1 and COM2, at 115,200 bits per second.

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Disks:

#define ATA_DISKS_PER_CHANNEL	2
#define ATA_RAW_SECTORS			128		//The most of one SYS_ATA_READSECTORS or SYS_ATA_WRITESECTORS.

//ATADISKINFO.uReserved[ATADISK_BUS]: how the disk is connected.
#define ATADISK_BUS				0
#define ATADISKBUS_IDE			0
#define ATADISKBUS_SATA			1
#define ATADISKBUS_NVME			2
#define ATADISKBUS_USB			3
#define ATADISKBUS_VIRTUAL		4		//Of Hyper-V.

typedef struct _tag_Hard_Drive_Information {
	char sModel[40];
	char sSerialNumber[24];
	char sFirmwareRev[12];

	uint uHeads;
	uint uSectorsPerTrack;
	uint uBytesPerSector;
	uint uCylinders;
	uint uSectors;
	ui64 uCapacity;		//In bytes.

	bool bPresent;
	uint uReserved[4];
} ATADISKINFO, *LPATADISKINFO;

typedef struct _tag_Sys_Channel_Info {
	ushort uDisks;
	ushort uMaxDisks;
	bool bPresent;
	uint uReserved[2];
} SYSCHANNELINFO, *LPSYSCHANNELINFO;

#define SFS_MAX_READ_BLOCKS	64	//For SYS_SFS_READBLOCKS.

typedef struct _tag_Sys_SFS_Disk_Info {
	unsigned char cIdentifier;	//Drive letter.
	ushort uChannel;
	ushort uDisk;
	ui64 uCapacity;
	uint uReserved[2];
} SYSSFSDISKINFO, *LPSYSSFSDISKINFO;

//The write cache of the disks, see SYS_SFS_SETCACHE and System\IOCache.yaml. What is written stays in memory, and goes to the disk
//	with SYS_FILE_SYNC or SYS_SFS_SYNC, when the cache is full, when it waited uFlushAfter, and before TightOS turns off or restarts.
#define IOCACHE_MAX_MB			1024
#define IOCACHE_LETTERS			27		//Drive letters that are never cached, with a 0 at the end.

typedef struct _tag_IO_Cache_Settings {
	bool bEnabled;
	uint uMegabytes;			//Memory for it, 1 to IOCACHE_MAX_MB. With 0 the kernel chooses it.
	uint uFlushAfter;			//Milliseconds that something written may wait before it goes to the disk anyway.
	char sExclude[IOCACHE_LETTERS];	//Like "DE": what is written there goes to the disk at once.
	uint uReserved[4];
} SYSIOCACHESETTINGS;

typedef struct _tag_IO_Cache_Info {
	SYSIOCACHESETTINGS Settings;
	uint uPieces;				//Of IOCACHE_PIECE bytes, that fit in it.
	uint uUsed;					//That hold something.
	uint uChanged;				//That hold something that the disk does not have yet.
	ui64 uWritten;				//Bytes that were written to the cache.
	ui64 uFlushed;				//Bytes that went from the cache to the disk.
	ui64 uReadFromCache;		//Bytes that were read from the cache instead of the disk.
	uint uFlushes;				//Times that it wrote to the disk.
	uint uErrors;				//Writes to the disk that failed. What they had stays in the cache, and is tried again.
	uint uReserved[4];
} SYSIOCACHEINFO;

#define IOCACHE_PIECE			4096

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files:

#define BOOT_DISK_LETTER		'X' //Read-only disk in memory, with the files that the boot loader has loaded.
#define CD_DISK_LETTER			'D' //Only if there is a CD drive, otherwise a hard disk can have this letter.

#define FILE_ERROR				0xFFFFFFFFu	//From SYS_FILE_READ and SYS_FILE_WRITE: they move at most 4 GB at a time.
#define FILE_NO_SIZE			0xFFFFFFFFFFFFFFFFull	//From SYS_FILE_GETSIZE. Files can be as large as the disk.

//Modes of SYS_FILE_OPEN. A file can be open several times for reading, or once for writing.
#define FILE_READ				0x0001u
#define FILE_WRITE				0x0002u
#define FILE_CREATE				0x0004u //Create the file if it does not exist.
#define FILE_TRUNCATE			0x0008u //Remove the current contents. Requires FILE_WRITE.
#define FILE_APPEND				0x0010u //Start at the end of the file.
#define FILE_SHARED				0x0020u //Others can open it at the same time with FILE_SHARED, also for writing. See SYS_FILE_LOCK.

//SYS_FILE_WATCH.
#define FILEWATCH_SUBTREE		0x0001u	//Also what is in the directories in it, and so on.

//SYSFILEEVENT.uAction.
#define FILEEVENT_ADDED			1	//A file or directory was created.
#define FILEEVENT_REMOVED		2	//It was deleted.
#define FILEEVENT_CHANGED		3	//What is in the file, its time or its attributes.
#define FILEEVENT_RENAMED_FROM	4	//Renamed or moved away: the old name.
#define FILEEVENT_RENAMED_TO	5	//The new name, or something that was moved here.
#define FILEEVENT_OVERFLOW		6	//Too many were not received, some are lost. Read the directory again.
#define FILEEVENT_GONE			7	//The watched directory was deleted or renamed. Nothing more comes.
#define FILEWATCH_MAX_QUEUED	256	//Events that wait to be received, before some are lost.

//What a watch sends. As large as its name needs: the fields before sName, the name and its null.
typedef struct _tag_SYS_FileEvent {
	uint uAction;						//FILEEVENT_*
	uint uReserved;						//0.
	char sName[APPLICATION_MAX_PATH];	//Within the watched directory, "" for FILEEVENT_OVERFLOW and GONE.
} SYSFILEEVENT;

//Locks of SYS_FILE_LOCK. They belong to the handle, and go when it is closed. Reading and writing do not look at them: they are for
//	handles that agree to use them. Each handle has at most FILE_MAX_LOCKS ranges.
#define FILE_LOCK_NONE			0	//Unlocks.
#define FILE_LOCK_SHARED		1	//Others can also have a shared lock on these bytes, but no exclusive one.
#define FILE_LOCK_EXCLUSIVE		2	//Others can have no lock on these bytes.
#define FILE_MAX_LOCKS			8

#define FILE_MAX_NAME			256 //Bytes of UTF-8, including the terminating null.

#define FILEATTRIB_USED			0x0001
#define FILEATTRIB_DIRECTORY	0x0002
#define FILEATTRIB_READONLY		0x0004
#define FILEATTRIB_HIDDEN		0x0008	//Explore and Desktop only display it when the user wants to see hidden files. Nothing else treats it differently.
#define FILEATTRIB_ALL			(FILEATTRIB_USED | FILEATTRIB_DIRECTORY | FILEATTRIB_READONLY | FILEATTRIB_HIDDEN)	//Any other bit is damage.
#define FILEATTRIB_CHANGEABLE	(FILEATTRIB_READONLY | FILEATTRIB_HIDDEN)	//By SYS_FILE_SETATTRIBUTES.

enum SFSERROR {
	SFSERROR_NONE = 0,
	SFSERROR_NO_DISK,			//There is no formatted disk with that letter.
	SFSERROR_NOT_FOUND,
	SFSERROR_PATH_NOT_FOUND,	//One of the directories in the path does not exist.
	SFSERROR_INVALID_NAME,
	SFSERROR_EXISTS,
	SFSERROR_IS_DIRECTORY,
	SFSERROR_NOT_DIRECTORY,
	SFSERROR_NOT_EMPTY,
	SFSERROR_IN_USE,
	SFSERROR_READ_ONLY,
	SFSERROR_DISK_FULL,
	SFSERROR_DISK_ERROR,		//The disk could not be read or written.
	SFSERROR_DAMAGED,			//The file system on the disk is damaged.
	SFSERROR_TOO_MANY_FILES,	//There is no memory for another open file.
	SFSERROR_INVALID_PARAMETER,
	SFSERROR_NO_DISC,			//The CD drive is empty.
	SFSERROR_NOT_SUPPORTED,		//The disc has another kind of contents, like music.
	SFSERROR_NOT_SAME_DISK,		//Moving to another disk: copy and delete instead.
	SFSERROR_INTO_ITSELF,		//Moving a directory into itself, or into one of its subdirectories.
	//The kernel does not use these, they are for copying and deleting with FileSystem.h.
	SFSERROR_NO_MEMORY,
	SFSERROR_CANCELED,
	SFSERROR_CHANGED,			//Something else was written to the disk, see SYS_SFS_REPAIR.
	//The kernel uses these again.
	SFSERROR_LOCKED,			//Another handle has a lock on those bytes, see SYS_FILE_LOCK.
	SFSERROR_TOO_MANY_LOCKS,	//The handle has FILE_MAX_LOCKS ranges already.
	//Only from a disk of another process, see SYS_DRIVE_CREATE:
	SFSERROR_NOT_ALLOWED
};

typedef struct _tag_File_Time { //Also the format on the disk, must be 8 bytes.
	ushort uYear;
	byte uMonth;
	byte uDay;
	byte uHour;
	byte uMinute;
	byte uSecond;
	byte uReserved;
} SYSFILETIME, *LPSYSFILETIME;

#define DISKTYPE_HARD			1
#define DISKTYPE_CD				2
#define DISKTYPE_BOOT			3 //BOOT_DISK_LETTER
#define DISKTYPE_SERVED			4 //Of a process, see SYS_DRIVE_CREATE.
#define DISK_NAME_SIZE			48

typedef struct _tag_Disk_Info {
	char cLetter;
	byte uType;			//DISKTYPE_*
	bool bReadOnly;
	byte uPadding;
	ui64 uCapacity;		//In bytes, 0 if it is not known, like for a CD.
	ui64 uFree;			//In bytes.
	char sName[DISK_NAME_SIZE];	//Of DISKTYPE_SERVED, "" for the others.
	uint uReserved[4];
} SYSDISKINFO, *LPSYSDISKINFO;

#define NET_NOWAIT				1u		//SYS_NET_CONNECT and SYS_NET_SEND.
#define NETPOLL_MAX				1024u	//Items of one SYS_NET_POLL.
//What is so of a handle, see NETPOLL. The last three are also there without asking for them.
#define NETPOLL_IN				0x01	//Receive or accept does not wait: there is data, a connection, or the end.
#define NETPOLL_OUT				0x04	//There is room to send.
#define NETPOLL_ERROR			0x08	//The connection was reset or could not be made.
#define NETPOLL_HANGUP			0x10	//Both directions have ended.
#define NETPOLL_INVALID			0x20	//Not a handle of this process.

typedef struct _tag_Net_Poll {
	uint uHandle;		//Of TCP, listening or UDP.
	ushort uWanted;		//NETPOLL_IN and NETPOLL_OUT.
	ushort uReady;		//What is so.
} NETPOLL;

#define NET_ERROR				0xFFFFFFFFu
#define NET_TIMEOUT				0xFFFFFFFEu
#define NET_UDP_MAX_DATA		1472 //The most that fits in one Ethernet frame.
#define NET_DNS_SERVERS			3 //The most that are used, each when the ones before it do not answer.

typedef struct _tag_Net_Info {
	char sCard[32];		//The name of the network card.
	byte uMac[6];
	bool bDhcp;			//The address came from DHCP.
	bool bConfigured;	//Has an address.
	bool bNoLink;			//No cable is connected, or no Wi-Fi network. False for a card that can not tell, like an NE2000.
	bool bWired;		//There is a card for a cable, used or not.
	uint uSpeed;			//Of the link in Mbit/s, 0 without one and for a card that can not tell. See Wifi for the rate of a wireless one.
	uint uIp;
	uint uMask;
	uint uGateway;
	uint uDns[NET_DNS_SERVERS];	//0 for those that are not there.
	bool bOwnDns;		//They were set, and do not come from DHCP.
	uint uFramesIn;
	uint uFramesOut;
	uint uReserved[8];
} SYSNETINFO, *LPSYSNETINFO;

#define WIFI_MAX_NAME			32
#define WIFI_MAX_PASSWORD		64 //8 to 63 characters, or the key itself as 64 hex digits.

enum WIFISECURITY {
	WIFISECURITY_OPEN = 0,		//Everybody can read what is sent.
	WIFISECURITY_WPA2,			//With a password.
	WIFISECURITY_OTHER			//TightOS can not join it: WPA3 or WEP only, or it wants a user name.
};

enum WIFISTATE {
	WIFI_IDLE = 0,				//No network is wanted.
	WIFI_FAILED,				//It gave up, see uError.
	WIFI_SEARCHING,				//The network is not there, or it did not work and is tried again.
	WIFI_JOINING,
	WIFI_SECURING,				//The access point has accepted this system, and checks the password.
	WIFI_CONNECTED
};

//What went wrong last. It can be there while the network is tried again.
enum WIFIERROR {
	WIFIERROR_NONE = 0,
	WIFIERROR_NOT_FOUND,		//Nobody has this name.
	WIFIERROR_SECURITY,			//The network has WIFISECURITY_OTHER, or a password where none was given, or the other way around.
	WIFIERROR_NO_ANSWER,		//The signal can be too weak.
	WIFIERROR_REFUSED,
	WIFIERROR_KEY,				//The password is wrong.
	WIFIERROR_LOST,
	WIFIERROR_ADAPTER
};

//A network that is there. One with several access points is only listed once, with the best of them.
typedef struct _tag_Wifi_Network {
	char sName[WIFI_MAX_NAME + 1];
	byte uAddress[6];
	uint uChannel;				//Up to 14 is 2.4 GHz, the others are 5 GHz.
	int iSignal;				//In dBm: -30 is very strong, -90 hardly there.
	uint uSecurity;				//WIFISECURITY_*
	bool bSaved;				//The system knows its password, see SYS_WIFI_CONNECT.
	uint uAge;					//Milliseconds since it was heard last.
	uint uReserved[4];
} WIFINETWORK;

typedef struct _tag_Wifi_Connect {
	char sName[WIFI_MAX_NAME + 1];
	char sPassword[WIFI_MAX_PASSWORD + 1];	//"" for an open network, or for one that is saved.
	bool bSave;					//Once it has worked, the system joins it by itself from then on.
	uint uReserved[4];
} WIFICONNECT;

typedef struct _tag_Wifi_Status {
	uint uState;				//WIFI_*
	uint uError;				//WIFIERROR_*
	bool bSearch;				//It looks for networks.
	char sCard[32];
	char sName[WIFI_MAX_NAME + 1];	//The network that is wanted, "" if there is none.
	byte uAddress[6];			//The rest is 0 without a connection.
	uint uChannel;
	int iSignal;
	uint uSpeed;				//Of the frames that are sent, in kBit/s.
	uint uSecurity;
	uint uReserved[8];
} WIFISTATUS;

typedef struct _tag_Net_Peer {
	uint uLocalIp;
	uint uLocalPort;
	uint uRemoteIp;
	uint uRemotePort;
	uint uReserved[2];
} SYSNETPEER, *LPSYSNETPEER;

typedef struct _tag_File_Info {
	char sName[FILE_MAX_NAME];
	uint uAttributes;	//FILEATTRIB_*
	ui64 uSize;			//In bytes, 0 for directories.
	SYSFILETIME Created;
	SYSFILETIME Modified;
	uint uReserved[4];
} SYSFILEINFO, *LPSYSFILEINFO;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Debugging, SYS_DEBUG_*.

#define DEBUG_MAX_DATA			65536u
#define DEBUG_MAX_REASON		80
#define DEBUG_REGISTERS			16		//In the order that debug information has: rax, rdx, rcx, rbx, rsi, rdi, rbp, rsp, r8 to r15.
#define DEBUG_REGISTER_RBP		6
#define DEBUG_REGISTER_RSP		7

enum DEBUGEVENTTYPE {
	DEBUGEVENT_STARTED = 1,		//Nothing of it was executed yet. uAddress is where it starts.
	DEBUGEVENT_BREAKPOINT,		//An int 3 (0xCC) at uAddress. The thread is behind it.
	DEBUGEVENT_STEP,			//The step is done. uPrevious is the address of its last instruction.
	DEBUGEVENT_CRASH,			//It has made an error, sReason. When it goes on, it is terminated.
	DEBUGEVENT_BREAK,			//SYS_DEBUG_BREAK. uThread is its first thread.
	DEBUGEVENT_EXITED			//uResult and iExitCode. There is nothing left of it.
};

typedef struct _tag_Debug_Event {
	uint uType;					//DEBUGEVENT_*
	uint uThread;
	ui64 uAddress;
	ui64 uPrevious;
	bool bMemory;				//It has crashed because it tried to use uMemory,
	bool bWrite;				//	and that was to write to it.
	ui64 uMemory;
	char sReason[DEBUG_MAX_REASON];
	uint uResult;				//PROCESSRESULT
	int iExitCode;
	uint uReserved[4];
} DEBUGEVENT;

#define DEBUGCONTINUE_STEP		0x01	//uThread stops after one instruction, or after the first one that is not from uFrom to before uTo.
#define DEBUGCONTINUE_ONLY		0x02	//Only uThread goes on, all others stay where they are.

typedef struct _tag_Debug_Continue {
	uint uThread;
	uint uFlags;				//DEBUGCONTINUE_*
	ui64 uFrom;					//The same as uTo for one instruction.
	ui64 uTo;
	uint uReserved[4];
} DEBUGCONTINUE;

typedef struct _tag_Debug_Registers {
	ui64 uGeneral[DEBUG_REGISTERS];
	ui64 uAddress;				//rip
	ui64 uFlags;
	byte Xmm[16][16];
} DEBUGREGISTERS;

typedef struct _tag_Debug_Thread {
	uint uId;
	ui64 uAddress;
	bool bInSystemCall;			//It waits in the kernel, and stops when it comes back.
	uint uReserved[2];
} DEBUGTHREAD;

typedef struct _tag_Debug_Module {
	char sName[LIBRARY_NAME_SIZE];	//Empty for the application.
	ui64 uAddress;				//What must be added to an address in its file. 0 for the application, which is linked for its place.
	ui64 uStart;				//Its memory.
	ui64 uBytes;
	uint uReserved[2];
} DEBUGMODULE;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Looking into the system, see API/Diagnostics.h.

#define KERNELLOG_CURRENT		0
#define KERNELLOG_PREVIOUS		1		//Of the time before the last restart, if the memory kept it. Its end says why the system stopped.

typedef struct _tag_Kernel_Log_Info {
	ui64 uFirst;				//The oldest byte that is left.
	ui64 uEnd;					//After the last one. 0 if there is no such log.
	bool bCrashed;				//It ends with an error of the kernel.
	uint uReserved[2];
} KERNELLOGINFO;

#define MAX_CRASHES				16
#define MAX_CRASH_FRAMES		24

typedef struct _tag_Crash_Frame {
	ui64 uAddress;
	ui64 uOffset;				//In the file of the module: an address of its symbols.
	char sModule[LIBRARY_NAME_SIZE];	//A library. Empty for the application.
} CRASHFRAME;

typedef struct _tag_Crash_Info {
	uint uProcess;
	uint uThread;
	ui64 uTime;					//GetTickCount64()
	char sPath[PROCESSINFO_PATH];
	char sReason[DEBUG_MAX_REASON];
	bool bMemory;				//It tried to use uMemory,
	bool bWrite;				//	and that was to write to it.
	ui64 uMemory;
	DEBUGREGISTERS Registers;	//Without Xmm.
	uint uFrames;
	CRASHFRAME Frames[MAX_CRASH_FRAMES];	//Where it was, then its callers.
	uint uReserved[4];
} CRASHINFO;

enum THREADSTATE {
	THREADSTATE_READY = 1,		//It waits for a CPU.
	THREADSTATE_RUNNING,
	THREADSTATE_WAITING,
	THREADSTATE_ENDED
};

typedef struct _tag_Thread_Info {
	uint uId;
	uint uProcess;				//0 for the kernel.
	uint uState;				//THREADSTATE_*
	uint uCpu;					//The one that runs it, or ran it last.
	ui64 uCpuTime;				//Milliseconds.
	uint uSysCall;				//The SYS_* that it is in, SYSCALL_INVALID for none.
	uint uMutexes;				//Of the kernel, that it has now.
	ui64 uQueue;				//The address of what it waits for, in the kernel. 0 if it does not wait.
	uint uGeneration;			//How often that was woken.
	bool bInterruptible;		//CTRL+C ends the wait.
	bool bTimed;				//The wait ends by itself,
	int iTimeLeft;				//	in this many milliseconds.
	char sName[24];
	uint uReserved[4];
} THREADINFO;

//For SYS_MEMORY_READ and WRITE, instead of the id of a process:
#define MEMORYSPACE_KERNEL		0u			//The kernel, which has all physical memory at its own address.
#define MEMORYSPACE_DEVICE		0xFFFFFFFFu	//The registers of a device, at their physical address. Moves 1, 2 or 4 bytes at a time: as many as the address and
											//	the rest can be divided by, and 8 when it is exactly those.

//For SYS_HARDWARE_READ and WRITE.
enum HARDWAREKIND {
	HARDWARE_PORT8 = 1,			//An I/O port.
	HARDWARE_PORT16,
	HARDWARE_PORT32,
	HARDWARE_PCI,				//A register of a PCI device, 32 bits: HARDWARE_PCI_ADDRESS(). Only one with a device.
	HARDWARE_MSR,				//A register of the CPU that the call runs on.
	HARDWARE_CONTROL			//CR0, CR2, CR3 and CR4, only to read.
};
#define HARDWARE_PCI_ADDRESS(uBus, uDevice, uFunction, uOffset)	(((uBus) << 16) | ((uDevice) << 11) | ((uFunction) << 8) | (uOffset))

typedef struct _tag_Pci_Info {
	byte uBus;
	byte uDevice;
	byte uFunction;
	byte uInterrupt;			//The IRQ that the BIOS assigned, 0xFF if none.
	ushort uVendor;
	ushort uDeviceId;
	byte uClass;
	byte uSubClass;
	byte uInterface;
	byte uRevision;
	uint uBars[6];				//Where its registers are, as it has them.
	uint uReserved[2];
} PCIINFO;

enum NETCONNECTIONSTATE {
	NETSTATE_UDP = 1,
	NETSTATE_LISTENING,
	NETSTATE_CONNECTING,
	NETSTATE_CONNECTED,
	NETSTATE_CLOSING
};

typedef struct _tag_Net_Connection_Info {
	uint uProcess;				//0 if its process has closed it already.
	uint uState;				//NETSTATE_*
	uint uLocalPort;
	uint uRemoteIp;				//0 for the first two states.
	uint uRemotePort;
	uint uReserved[2];
} NETCONNECTIONINFO;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//What SYS_DRIVE_NEXT asks for. The kernel has checked the paths: they have no letter, start with "\", and have no "." or "..", empty names or another
//	"\" at the end. The root directory is "\". It knows the position of each open file, and which process has it.

#define DRIVE_MAX_DATA			(256u * 1024)	//Of one request. Reading a large file takes several.

enum DRIVEREQUESTTYPE {
	DRIVE_OPEN = 1,				//sPath, uMode (FILE_*). The answer has uFile, which must not be 0, and uSize.
	DRIVE_CLOSE,				//uFile. Also when the process that had it has ended.
	DRIVE_READ,					//uFile, uPosition, uBytes. The answer has uBytes and the data. Less than what was asked for is the end of the file.
	DRIVE_WRITE,				//uFile, uPosition, uBytes and the data. The answer has uBytes.
	DRIVE_GETSIZE,				//uFile. The answer has uSize. Only for FILE_SHARED.
	DRIVE_SETSIZE,				//uFile, uPosition: the new size.
	DRIVE_SYNC,					//uFile
	DRIVE_GETINFO,				//sPath. The answer has one SYSFILEINFO as data. Never the root directory.
	DRIVE_DELETE,				//sPath
	DRIVE_MAKEDIRECTORY,		//sPath
	DRIVE_DELETEDIRECTORY,		//sPath
	DRIVE_READDIRECTORY,		//sPath, uPosition: 0, or what the previous answer had in uSize. uBytes: room for that many. The answer has uBytes, and
								//	SYSFILEINFOs as data.
	DRIVE_RENAME,				//sPath, sNewPath
	DRIVE_SETTIME,				//sPath, Time
	DRIVE_SETATTRIBUTES,		//sPath, uMode: those of FILEATTRIB_CHANGEABLE that it has now
	DRIVE_GETFREE				//The answer has uSize: the free space.
};

typedef struct _tag_Drive_Request {
	uint uId;					//For the answer.
	uint uType;					//DRIVE_*
	uint uFile;
	uint uMode;
	ui64 uPosition;
	uint uBytes;
	SYSFILETIME Time;
	char sPath[APPLICATION_MAX_PATH];
	char sNewPath[APPLICATION_MAX_PATH];
	uint uReserved[4];
} DRIVEREQUEST;

typedef struct _tag_Drive_Answer {
	uint uId;
	uint uError;				//SFSERROR_*
	uint uFile;
	uint uBytes;				//Of the data.
	ui64 uSize;
	uint uReserved[2];
} DRIVEANSWER;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
