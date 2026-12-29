# Plan: applications that keep running on a newer TediOS

## The goal

An application that was built for TediOS 1.3 runs on 1.7 without being built again. A change that breaks this stays possible: it raises the Major
version, everything is built again, and older applications are refused with a message that says why.

This covers the system calls and the shared libraries. [Drivers](Drivers.md) stay tied to the exact kernel that they were built with: they use its
structures directly.

## Where we are

| What stops an older application | Where |
|---|---|
| `SYSCALL_VERSION` has to be equal to that of the kernel | `ElfImage.cpp` |
| A library version is a hash of all headers of the library, and has to be the same | `HashHeaders()` in `Builder.cpp` |
| System calls are numbered by their place in an `enum`: a call in the middle renumbers those after it | `SysCall.H` |

Both versions have to go. `SysCall.H` is in `Common`, so a new call also changes the version of `TEDIOS.BXL`, which every application uses.

## The version

One header, `Source/Common/Version.h`, and nothing else has a number:

```c
#define TEDIOS_ABI_MAJOR	1	//Raise for a change that breaks older applications. Minor goes back to 0.
#define TEDIOS_ABI_MINOR	0	//Raise when something is only added.
```

The build writes both into every application and library, in the `TediOS` note that has `SYSCALL_VERSION` now. A library version is named after the
Major version, like `FORMS_1`, instead of after a hash.

| Built for | System | Result |
|---|---|---|
| 1.3 | 1.3 or 1.7 | Runs |
| 1.7 | 1.3 | Refused: "needs TediOS 1.7 or newer" |
| 1.x | 2.x | Refused: "was built for TediOS 1, build it again" |

## The rules within one Major version

| Allowed, raises Minor | Needs a new Major |
|---|---|
| A new system call, with a new number | Removing a call or function, or using its number again |
| A new function or class in a library | Another parameter or result, also a new default argument on a function that exists |
| A new flag or value, where unknown ones were refused before | Another meaning of a value, or another value of a constant |
| Using a reserved field, a spare virtual function, or the space after the size of a structure | A field added, moved or removed in a structure or class that applications see |
| A new private member behind the hidden pointer | A new virtual function, or another order |

Inline functions, templates and constants in headers are compiled into the application. An old application keeps the old code, so what they use has to
stay as it is.

## The phases

This work is part of 1.0, which is now: there is no version before it, and nothing to wait for. Phases 1 to 4 still change what applications are built
against. Major stays 1 while they are done, and everything is built again as often as that takes. The loader can only hold to the promise once phase 4
is in.

### 1. Clean up what will be frozen

Go through the system calls and the headers of the libraries, and fix what you do not want to keep: names, parameters, calls that nothing uses.
Decide which headers are public. What is not public can change at any time, so as little as possible should be.

### 2. System calls

- Every `SYS_*` gets an explicit number, with room between the groups. A number is never used again.
- The kernel finds its groups, like the calls for which it locks the disks, without relying on the order of the numbers.
- A structure that can grow starts with its size: the application sets it, and the kernel writes no more than that.
- A small record that comes in lists, like a directory entry, gets reserved fields instead. They must be zero, and the kernel checks what comes in.
- Unused flag bits are refused, so that they can get a meaning later.
- An unknown number returns `SYSCALL_INVALID`, as now.

### 3. Libraries

- Classes that applications can derive from or create, like `Control` and `Form`, keep their data behind one hidden pointer.
- They get spare virtual functions. Which classes, and how many, follows from how often each has changed so far.
- Templates such as `List<>` and `String` are inside the application's own objects. Their layout is frozen, so finish it first.
- A library that an application has next to itself has to be of the same Major version as the system.
- Libraries from others, like `SQLITE.BXL` or `ZLIB.BXL`: a new release of their source can break what they offer. Check that before taking it, and
  raise Major, or keep the old one.

### 4. The loader and the build

- `Version.h` replaces `SYSCALL_VERSION` and the header hash of the libraries. The hash of the kernel headers stays, for drivers.
- `ElfImage.cpp` compares as in the table above. `PROCESS_WRONG_VERSION` is split in two: too old, and too new. The shell and the desktop say which.
- The installer and `install` replace the whole system, never single libraries of another Major version.
- The SDK on the disk is of the same version as the system, so what is compiled on TediOS gets the right numbers.

### 5. The guard

A rule that only depends on memory gets broken. The build records, for each public header, what it promises: the numbers of the calls, the sizes and
field offsets of the structures, the virtual functions of the classes in order, and the exported names. GCC can write the layouts with
`-fdump-lang-class`; `nm` gives the names.

The record is a text file per library, in the repository. The build compares:

- Something is gone or has moved, and Major is the same: the build fails and names it.
- Something is new, and Minor is the same: the build fails too.
- A new Major version writes a new record.

Changes of meaning can not be found this way. Those stay a matter of review.

### 6. Tests

Once phases 1 to 4 are done, keep a few applications, built for 1.0, as files that are never built again: one for the console, one with forms that derives from several controls, one
that uses many system calls. Every release runs them. This is the only test of the promise itself.

## Documentation

Each phase is finished when its documentation is.

| Document | What changes | Phase |
|---|---|---|
| `Kernel/Compatibility.md` (new) | The promise, the version numbers, the table of what needs a new Major, how to raise one. It replaces this plan | 4 |
| `Kernel/Extending.md` | The steps for a new system call: its number, structures, Minor | 2 |
| `API/SystemCalls.md` | The fixed numbers and the new rules. It also says that the version is 63, and it is 64 | 2 |
| `Kernel/Libraries.md` | Versions, and *Replacing a library*: a change in a header no longer means building the applications again | 4 |
| `API/*.md`, `Controls/*.md`, `Libraries/*.md` | Changed structures and classes, and `Since 1.x` for what is added later | 3, then always |
| `Guide/Building.md` | What the build checks, and what to do when it fails | 5 |
| `Forms/Design.md`, `Guide/Applications.md` | How to derive from a control with a spare virtual function, and what an old application sees | 3 |
| `Kernel/README.md` | A link to `Compatibility.md` | 4 |

A list of what each Minor version added belongs in `Compatibility.md`.

## Decided

- **Building for an older version** is not possible: an application asks for the version that it was built on.
- **1.0 is now**, not when the tests pass.
- **Drivers** stay tied to the exact kernel. They are easy to build again.
