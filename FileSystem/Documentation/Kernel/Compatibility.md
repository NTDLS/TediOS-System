# Applications on a newer TightOS

An application that was built for TightOS 1.3 runs on 1.7 without being built again. A change that would break that is still possible: it raises
the Major version, everything is built again, and older applications are refused with a message that says why.

This covers the [system calls](../API/SystemCalls.md) and the [libraries](Libraries.md) of TightOS.

**The promise has not started yet.** Until the first release, [the check of the build is off](#turning-the-check-on-and-off): classes and functions
change as needed, and everything is built together. The reserved members and spare virtual functions of existing classes are kept for after it.

## The version

`Source/Common/Version.h` has the only version numbers:

```c
#define TIGHTOS_ABI_MAJOR	1	//Raise for a change that breaks older applications. Minor goes back to 0.
#define TIGHTOS_ABI_MINOR	0	//Raise when something is only added. Patch goes back to 0.
#define TIGHTOS_ABI_PATCH	0	//Raise for a fix that changes nothing an application is built against. Only displayed.
```

`TIGHTOS_ABI_PATCH` does not decide what runs: TightOS displays it, like `1.5.0`, and nothing else reads it.

The build writes Major and Minor into every application and library, in the `TightOS` note. A library of TightOS has its Major version as the version of its
symbols, like `FORMS_1`. `GetSystemVersion()` gives the version of the system that runs, see [Memory and system](../API/System.md#the-version).

| Built for | System | Result |
|---|---|---|
| 1.3 | 1.3 or 1.7 | Runs |
| 1.7 | 1.3 | Refused, `PROCESS_TOO_NEW`: "needs TightOS 1.7 or newer" |
| 1.x | 2.x | Refused, `PROCESS_TOO_OLD`: "was built for an older TightOS than 2, build it again" |

An application asks for the version that it was built on. It can not be built for an older one: build it on that one.

## What is not covered

| What | Why |
|---|---|
| [Drivers](Drivers.md) | They use the structures of the kernel directly, and are built with it. A driver for another kernel is not loaded |
| Libraries of other repositories, like those of the games | They belong to their applications and are installed with them. Their version is a hash of their headers, and has to be the same |
| Archives, which are [linked into the application](Libraries.md) | The application has its own copy |
| Another meaning of something | The build can not see it. It stays a matter of review |

## What may change within a Major version

| Allowed, and raises Minor | Needs a new Major |
|---|---|
| A new system call, with a new number | Removing a call, or using its number again |
| A new function or class in a library | Removing a function, or another parameter or result, also a new default argument on a function that exists |
| A new flag or value, where unknown ones were refused before | Another meaning of a value, or another value of a constant |
| A field in place of a reserved one, in a structure of a system call | A field added, moved or removed in a structure that applications see |
| A new private member in the reserved room of a class | A class of another size, or a member that moved |
| A spare virtual function that gets a use | A new virtual function, or another order |
| A new default in an application that it chooses itself | A change of what an old application relies on |

Inline functions, templates and constants in headers are compiled into the application. An old application keeps the old code, so what they use has
to stay as it is. `String`, `List<>`, `Rect` and `EventHandler` are inside the objects of applications: their layout is frozen.

A change in a `.cpp` file that changes none of this needs no new number.

## How to add something

After each of these, the build asks for a higher `TIGHTOS_ABI_MINOR` if it has not been raised since the last [record](#the-check-of-the-build), and
writes the new record. Add a line to [what each version added](#what-each-version-added), and `Since 1.x` where it is documented.

### A system call

See [Changing the kernel](Extending.md#a-new-system-call). It gets a new number in its group, and no number is ever used again.

### A field in a structure of a system call

Most structures of `SysCall.H` end in `uReserved`. Applications set them to 0, and the kernel refuses other values, so a new field can take their
place. 0 has to mean what the call did before. A structure that grows beyond its room needs a new structure and a new call.

### A function or a class in a library

Add it. A new class that applications create or derive from gets reserved room and spare virtual functions from the start, and a constructor that is
in the `.cpp` file: one in the header is compiled into the application, and can not set members that come later.

### A member of a class

Classes of the libraries end in reserved room:

```cpp
private:
	void *pReserved[4];	//Room for new members, see Documentation\Kernel\Compatibility.md.
```

Put the new member before it, and make the array smaller by as much, so that the size of the class stays the same. Set the member in the
constructor, which is in the library. An `EventHandler` takes the room of one pointer. When the room is used up, the last pointer can point to a
structure with more.

### A virtual function

A class that applications derive from has spare virtual functions, like `ReservedControl1()`. A new virtual function takes the place of one of them
in the class, at the same place in the list, with its new name. Applications that are already built look for the old name, so the library has to
give the new function that name too:

```cpp
//OnFoo() was ReservedControl1() until 1.3.
asm(".globl _ZN7Control16ReservedControl1Ev\n"
	".set _ZN7Control16ReservedControl1Ev, _ZN7Control5OnFooEv\n");
```

The names are those of the linker: `x86_64-elf-nm Obj\...\Control.o` displays them. The build fails when the old one is missing.

Two things to know:

- An application that was built before does not override the new function, and a class of a library between them does not either: the new function
  of `Control` is what such an application calls, even if `Button` now has its own. A class that needs its own version has to use a spare of its own.
- For the same reason, a class of a library that overrides a function that it used to inherit does not reach applications that derive from that class
  and were built before. Their table still has the inherited one.

## The check of the build

**It is off now.** ABI is short for *application binary interface*: all that an application that is already built depends on, like the numbers of
the system calls, the names in the libraries, the size of each class and where its members are. Source code survives many changes that a built
application does not. This check finds those.

### Turning the check on and off

`TIGHTOS_ABI_CHECK` in `Source/Common/Version.h` is the switch: `0` is off, `1` is on. The next *Release* build obeys it. It only turns off the
check: applications still carry the version, and TightOS still refuses one that needs a newer system.

While it is off, nothing compares and nothing writes `Source/Abi`, so the records there get out of date.

To turn it on, like for a release:

1. Delete the directory `Source/Abi`.
2. Set `TIGHTOS_ABI_MAJOR` and `TIGHTOS_ABI_MINOR` to the version of the release.
3. Set `TIGHTOS_ABI_CHECK` to `1`.
4. Build. The records are written again, and are what later builds compare with. Commit them.

To turn it off, set `TIGHTOS_ABI_CHECK` to `0`.

### What it does when it is on

A rule that only depends on memory gets broken. `Source/Abi` has a record for each library of TightOS: the names that it exports, the sizes of its
public classes and structures, where their members and virtual functions are, and the values of its constants. The headers that count are those of
the [SDK](../Guide/SDK.md). `TIGHTOS.abi` includes the system calls and their structures.

A *Release* build compares each library with its record, and stops:

| Message | What to do |
|---|---|
| `This change to FORMS breaks applications that are already built` | Make it another way, which the message lists, or raise `TIGHTOS_ABI_MAJOR` and set `TIGHTOS_ABI_MINOR` to 0 |
| `FORMS has something new` | Raise `TIGHTOS_ABI_MINOR` |

With the right number, it writes the record again. Commit it with the change. Reserved members and spare virtual functions may disappear from a
record, the names of the spare functions for the linker may not.

A private member or function is only in the record when a header uses its name more than once: through an inline function, an application can depend
on it. All other private things can change freely, as long as the size of the class stays.

The check reads the debug information with `readelf`, so it runs on Windows, not when [TightOS builds itself](../Guide/Building.md#in-tightos).

## What each version added

| Version | Added |
|---|---|
| 1.0 | The start |
| 1.2 | The control [PathBar](../Controls/PathBar.md), also at the top of the file dialogs |
| 1.3 | [`FileVersion` and `ElfSection`](../API/Files.md#the-version-of-a-file) |
| 1.4 | The control [Wizard](../Controls/Wizard.md), and [`ToolBarButton::SetChecked()`](../Controls/ToolBar.md#members) |
| 1.5 | Icons beside the clock ([tray](../Forms/Form.md)) and `Form::Hide()`; a list that scrolls across, whose columns can be moved, with lines and without full row selection ([ListView](../Controls/ListView.md)); lines in a [TreeView](../Controls/TreeView.md); [ToolButton](../Controls/ToolButton.md) and [AnimationView](../Controls/AnimationView.md); `StatusBar::SetPanelWidth()`; `MB_DEFBUTTON2`; `FileAssociations::TypeName()` and [`AssociationsFile`](../Libraries/Associations.md#associationsfile) with `FileType` and `AssociationValues`; `Theme::SetOwn()`; `Painter::SetOwnFontSize()`; `strchr()` and `strrchr()` |
