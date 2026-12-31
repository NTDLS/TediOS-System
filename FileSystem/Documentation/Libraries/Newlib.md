# Newlib

The whole C standard library, for applications from others: [newlib](https://sourceware.org/newlib/) 4.6.0, on top of TightOS. An application that uses it is
written like on other systems: it has a `main()`, includes `<stdio.h>`, and opens files with `fopen()`. It is `NEWLIB.BXL`.

```c
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
	FILE *pFile = fopen("numbers.txt", "w");
	if(!pFile)
	{
		perror("numbers.txt");
		return EXIT_FAILURE;
	}
	for(int iArgument = 1; iArgument < argc; iArgument++)
	{
		fprintf(pFile, "%2$-10s %1$8.3f\n", atof(argv[iArgument]), argv[iArgument]);
	}
	return fclose(pFile) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

Its [project](../Guide/Building.md#the-project-of-an-application) names the library:

```json
"linker": { "libraries": ["Newlib"] }
```

`clibtest` tests it, and `threadtest` its threads together with those of C++, see [Applications](../Guide/Applications.md). In TightOS, [`tcc`](TinyCC.md) and [`gcc`](GCC.md) compile for it: its headers are in `\Apps\VisualDev\Development\Includes`.

## Which C library

| | Newlib | [CRuntime](CRuntime.md) |
|---|---|---|
| For | Whole applications from others | Libraries from others, like SQLite, that are used by applications of TightOS |
| Has | Everything of C, and much of POSIX | About 60 functions |
| Starts at | `main()` | `ApplicationMain()`, like all of TightOS |
| Used by | What names it | What needs it, by itself |

An application or a library uses one of the two. That is why Newlib is never used by itself: the functions have the same names. A library of C code for
applications with Newlib has the line `uses Newlib` in its [`Library.txt`](README.md#sources-in-several-directories).

The code of TightOS uses neither, it has the [API](../API/README.md).

## What is there

- `printf()` and `scanf()` with everything: `long long`, `long double`, `%zu`, `%a`, `%2$s`, and numbers that are exact to the last digit.
- Files, directories, `tmpfile()`, `mkstemp()`, `glob()`, `scandir()`, `getline()`, memory as a file.
- `math.h`, `complex.h` and `fenv.h`, also for `float` and the 80 bits of a `long double`.
- Regular expressions, `getopt_long()`, `qsort()`, `bsearch()`, hash tables and trees.
- Time zones, `strftime()`, `strptime()`, `clock()`, `clock_gettime()`, `nanosleep()`.
- `setlocale()` with `C.UTF-8`, and `wchar_t`.
- `errno`, `strtok()` and the like for each thread.
- POSIX threads: `pthread_create()`, mutexes, conditions, read-write locks, barriers, spinlocks, keys and `pthread_once()`. They are the [threads of TightOS](../API/Threads.md) underneath.
- Semaphores (`semaphore.h`), UTF-16 and UTF-32 (`uchar.h`), the CPU time of a thread with `CLOCK_THREAD_CPUTIME_ID`, and [`pthread_np.h`](#pthread_nph).
- `mmap()` for files and memory, `statvfs()`, `uname()`, `getrlimit()`, and `ioctl()` with `TIOCGWINSZ` for the size of the console.
- `getppid()`, `chown()`, `getgrgid()`, `dirfd()`, `fstatat()`, `utimensat()`, `futimens()` and `timespec_get()`. A directory has no owner or group,
  so `chown()` changes nothing.
- `malloc()` with the heap of TightOS, so C and C++ code can free what the other allocated. `posix_memalign()` too.
- C++. With [LibStdCxx](GCC.md#the-c-library-in-the-build-on-the-pc) also exceptions and the C++ library. The constructors of global objects run before `main()`, and the destructors at the end.
- The attributes `constructor` and `destructor` for functions, in C too.
- [Sockets](#sockets), `poll()`, `select()`, `socketpair()`, `pipe()` and the names of systems.

## How TightOS does it

| What | How |
|---|---|
| Paths | With `/` or `\`, and with a drive or without |
| `/tmp` | The directory `Temp` [of the application](../API/Settings.md#where-the-files-are), like `Apps\Gcc.bxe.Temp`, made when it is used |
| `/dev/null` | Is there. There are no others in `/dev` |
| Text and binary files | The same: `"r"` and `"rb"` read every byte, also the `\r` of `\r\n` |
| Input | [What the application was given](../API/Applications.md#giving-an-application-its-input), or else the keyboard, line by line. Ctrl+Z on an empty line is the end |
| `stdout` and `stderr` | The same place: a process has one output. When another process reads it, `stdout` comes in blocks, or line by line from an application with forms |
| `unlink()` of an open file | It goes when this process closes it. Another process that has it open is an error, `EBUSY` |
| Writing past the end | Fills the gap with zeros. They are written, so a large gap takes time and space |
| `rename()` | Replaces the file that has the new name. Not to another disk: `EXDEV` |
| `st_ino` | A number made of the path |
| `st_atime`, `st_ctime` | The time of the last change, the only one that TightOS has |
| Permissions | A read-only file has no `w`. `chmod()` can not change that |
| Ctrl+C | `SIGINT`, the next time that the process reads, writes or sleeps. Without a handler the process exits with 130 |
| `link()`, `symlink()` | Always `EPERM`: TightOS has no links |
| Other signals | Only from the process itself, with `raise()` and `alarm()`. All threads have the same handlers. The handler of `sigaction()` can have three parameters, `SA_SIGINFO` |
| `mmap()` of a file | Reads the whole part of the file at once. `munmap()` or `msync()` writes it, with `MAP_SHARED` and `PROT_WRITE`. No `MAP_FIXED` |
| `mmap()` with `MAP_ANONYMOUS` | [Memory](../API/Memory.md) of its own: `MAP_FIXED`, `PROT_NONE`, which only reserves, `mprotect()` of single pages and `munmap()` of a part |
| `PROT_EXEC` | Always `ENOTSUP` |
| `int pthread_kill(pthread_t thread, int sig)` | For the calling thread it is `raise()`. For another thread only `sig` 0 returns 0, any other signal gives `ENOTSUP`: no thread can signal another |
| The stack of a thread | 1 MB with `pthread_create()`, other than the 64 KB of `CreateThread()` |
| `pthread_cancel()` | Always `ENOSYS`: no thread can end another |
| `pthread_attr_setstack()`, `pthread_attr_setstackaddr()` | Always `ENOTSUP`: a thread gets a stack of its own |
| Priorities of threads | There are none: `pthread_getschedparam()` says `SCHED_OTHER`, `pthread_setschedparam()` accepts only that with priority 0 |
| `system()` | Runs the command as `shell /c` does, with the environment as `setenv()` left it |
| Time | `TZ` is made of `timeZone` and `summerTime` in [Preferences.yaml](../API/Preferences.md), unless it is set already |
| Open files | 256, `OPEN_MAX` |

An application also starts on a new line: the cursor is still behind its command, which code from others does not expect.

## Sockets

A socket is a file number: `read()`, `write()`, `close()`, `fcntl()` and `fstat()` work with it. They are the [network of TightOS](../API/Network.md)
underneath. The headers are the usual ones: `sys/socket.h`, `netinet/in.h`, `netinet/tcp.h`, `arpa/inet.h`, `netdb.h`, `poll.h`, `sys/select.h` and
`sys/uio.h`.

| What | Functions |
|---|---|
| Connections and datagrams | `socket()`, `bind()`, `listen()`, `accept()`, `accept4()`, `connect()`, `shutdown()` |
| Data | `send()`, `recv()`, `sendto()`, `recvfrom()`, `sendmsg()`, `recvmsg()`, `readv()`, `writev()` |
| About a socket | `getsockopt()`, `setsockopt()`, `getsockname()`, `getpeername()` |
| Waiting | `poll()`, `select()`, for at most `FD_SETSIZE` (256) files |
| Two ends of its own | `socketpair()`, `pipe()` |
| Names and addresses | `getaddrinfo()`, `freeaddrinfo()`, `getnameinfo()`, `gai_strerror()`, `gethostbyname()`, `getservbyname()`, `inet_pton()`, `inet_ntop()`, `inet_aton()`, `inet_addr()`, `inet_ntoa()` |

`O_NONBLOCK`, `SOCK_NONBLOCK`, `FIONBIO`, `MSG_DONTWAIT`, `MSG_PEEK`, `MSG_WAITALL`, `SO_ERROR`, `SO_RCVTIMEO` and `SO_SNDTIMEO` do what they do elsewhere.

Where it is not as on other systems:

- Only IPv4. `socket()` with `AF_INET6` gives `EAFNOSUPPORT`. `inet_pton()` and `inet_ntop()` also know addresses of IPv6.
- `socketpair()` and `pipe()` are connections of the system to itself, so `poll()` works with them. There is no file of `AF_UNIX`.
- The options of TCP, like `TCP_NODELAY`, and the sizes of the buffers are accepted and change nothing.
- `MSG_PEEK` shows what one read of the network got, at most 4096 bytes.
- `getnameinfo()` gives numbers only. `getservbyname()` knows a few common services.
- `poll()` of the keyboard together with sockets looks for keys every 20 ms. The end of another process's input is reported as ready.

## pthread_np.h

What POSIX does not have, for garbage collectors and the like. They are [suspending threads](../API/Threads.md#suspending-threads) underneath, read
there what a thread must not do while another one stands still. All return 0, or a number of `errno.h`.

```c
struct pthread_registers_np {
	unsigned long long general[16];		/* rax, rdx, rcx, rbx, rsi, rdi, rbp, rsp and r8 to r15. */
	unsigned long long address;			/* rip */
};

int pthread_getattr_np(pthread_t id, pthread_attr_t *attributes);
int pthread_suspend_np(pthread_t id);
int pthread_resume_np(pthread_t id);
int pthread_getregisters_np(pthread_t id, struct pthread_registers_np *registers);
```

| Function | What it does |
|---|---|
| `pthread_getattr_np()` | The stack of the calling thread, for `pthread_attr_getstack()` and `pthread_attr_getstackaddr()`. `ENOTSUP` for another thread |
| `pthread_suspend_np()` | Stops another thread |
| `pthread_resume_np()` | Lets it go on |
| `pthread_getregisters_np()` | The registers of a suspended thread |

## unistd_np.h

```cpp
char getbootdisk_np(void);
```

The letter of the disk that TightOS started from, like `'C'`, for the files in its `System` directory. Not every system has it on `C:`.

## Headers that TightOS adds

| Header | What it has |
|---|---|
| `<alloca.h>` | `void *alloca(size_t size)`, a macro: memory on the stack, gone when the function returns. |
| `<limits.h>` | As of Newlib, and `LLONG_MIN`, `LLONG_MAX` and `ULLONG_MAX` also in C++. |
| `<sys/ioctl.h>` | `ioctl()`, and `_IO`, `_IOR`, `_IOW` and `_IOWR`, which make the number of a request as Linux does. |
| `<sys/random.h>` | `int getentropy(void *pBuffer, size_t uBytes);` |

## What is missing

`fork()`, `exec*()`, `popen()`, `dlopen()`, `sbrk()` and IPv6. Their headers can be there, so using one is a
link error that names it. Start processes with `spawnv()` and `spawnvp()` of `<process.h>`, which wait until it has ended, or with
[`RunApplication()`](../API/Applications.md).

The arguments of an application are 1 MB at most, `ARG_MAX`. `spawnv()` passes each one on as it is, also empty ones and those with spaces or quotes. In `system()`, a `"`
is written as in the [shell](../Guide/Shell.md).

## Together with the API

The headers of TightOS and those of the C library work together, in any order:

```cpp
#include <stdio.h>
#include "Common/Application/API.h"
```

What both have, like `printf()` and `malloc()`, comes from the C library then: `HAS_C_LIBRARY` in `Source/Common/Types.h` does that. In TightOS, the header is
`<TightOS/API.h>`, see [the SDK](../Guide/SDK.md).

`Source/Common/Newlib/README.txt` says where newlib comes from, what is changed in it, and how to update it.
