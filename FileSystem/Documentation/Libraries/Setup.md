# Setups

A setup is one file, `{Name}-Setup.bxe`, that installs an application to `Apps\{Name}` of the disk that TightOS started from. The user does not choose where.
[Add / Remove Programs](../Guide/Applications.md#addremove) removes it again.

It is made from a script, `{Name}.setup`, with [Setup Editor](../Guide/Applications.md#setupeditor) or with `package {Name}.setup [output]`. No
compiler for C or C++ is involved: the script is read, the files are zipped, and the zip file is put behind a copy of the application `SetupStub`.

**On Windows**, `Tools\Bin\package.exe {Name}.setup [output]` of `TightOS-Build` does the same, from the same source. `BuildTools.bat` makes it. The setup file is for
TightOS, not for Windows.

```
..\TightOS-Build\Tools\Bin\package.exe C:\Projects\Snake\Snake.setup
```

- It takes `SetupStub` from `FileSystem\Apps` of the TightOS-System that it is in, so build TightOS first. The applications that it warns about, when
  one is missing, are looked for there too.
- Complete paths in `license`, `readme`, `icon` and `from` are those of Windows. Relative ones work the same on both, with `\` or `/`.
- The paths in `to`, in shortcuts and in what is registered are those of TightOS, with `\`.

## The script

YAML. Only `name`, `version` and `files` are required.

```yaml
name: Snake
version: 1.2.0
publisher: NTDLS
website: https://example.com/snake
license: License.txt
readme: Readme.md
icon: [Snake_16.png, Snake_32.png]

files:
  - from: Build\Snake.bxe
  - from: Sounds\*
    to: Sounds
  - from: Options.yaml
    keep: true

shortcuts:
  task_menu:
    - { name: Snake, application: Snake.bxe, menu: Games }
  taskbar:
    - { name: Snake, application: Snake.bxe }
  desktop:
    - { name: Snake, application: Snake.bxe, optional: true }

run_after: Snake.bxe

requires: 1.2
associations:
  - extensions: [snk]
    application: Snake.bxe
    icon: [Snake_16.png, Snake_32.png]
context_menu:
  - text: Open with &Snake
    application: Snake.bxe
    for: [file]
    extensions: [snk]
    arguments: '{file}'
path: true
startup:
  - { name: SnakeScores, application: Scores.bxe }
after_install: Setup.bat
before_uninstall: Cleanup.bat
```

| Key | |
|---|---|
| `name` | The name of the application and of its directory, up to 64 characters |
| `version` | Any text |
| `publisher`, `website` | Displayed by the setup. The website is a [link](../Controls/LinkLabel.md), also in Add / Remove Programs |
| `license` | A text file of up to 256 KB. The setup displays it on its first page, where *Next* is then *Agree*. It is not installed |
| `readme` | A file that is installed next to the application. The last page of the setup offers to open it in Notepad |
| `icon` | A PNG file, or a list of them in several sizes: the icons of the setup file. Without it, the one of `SetupStub` |
| `files` | What is installed, see below |
| `shortcuts` | See below |
| `run_after` | A file of the application that the last page offers to start |
| `requires` | The oldest version of TightOS it installs on, like `1.2` |
| `associations`, `context_menu`, `path`, `startup` | What is registered, see below |
| `after_install`, `before_uninstall` | Batch files among `files`, see below |

Paths of files that go into the setup (`license`, `readme`, `icon`, `from`) are complete, or relative to the directory of the script.

**Files.** `from` is a file, a directory (everything in it, also its directories), `directory\*` (the same) or a pattern like `directory\*.wav` (the
files that fit it). `to` is a directory in `Apps\{Name}`, or with a `\` in front [one outside it](#outside-the-application). With `keep: true` a file that is there already is not replaced, and it stays when the
application is removed without its data.

**Replacing.** `replace` says what happens to a file that is there already:

| `replace` | |
|---|---|
| `always` | It is replaced. This is what happens without `replace` |
| `newer` | Only if the file of the setup is newer: by their [versions](../Guide/Resources.md#the-version), and if one of them has none, by when they were changed. The same version is not newer |
| `never` | It stays as it is |
| `ask` | The user is asked, before anything is installed. `/silent` leaves it as it is |

Unlike a kept file, one that a setup brought is removed with the last application that has it. `replace` and `keep: true` can not be used together.

#### Outside the application

A `to` that starts with `\` is a directory of the disk that TightOS started from, for what has to be in a certain place, like data that a library reads
from `System`:

```yaml
files:
  - from: icudt79l.dat
    to: \System\Icu
```

- `\Apps` is not possible there: an application only installs to its own directory.
- The setup makes the directories that are missing. A file that is there already is replaced, unless `replace` or `keep: true` says otherwise.
- Removing the application deletes what the setup added, and the directories that are empty then. A file that was there before, like one that comes with
  TightOS, stays, and so does one with `keep: true`. A file that another installed application brought too stays until the last of them is removed.
- A new version of the application deletes what it does not have anymore, by the same rules.

**Shortcuts** go to `task_menu`, `taskbar` or `desktop`. Each has `name` and `application`, a file of the application or one that is installed. It can have
`arguments`, `icon`, `menu` (a submenu of the Task menu) and `optional: true`: the user can leave those out. A shortcut that is there already, and that
this application did not make, is not replaced.

One of `task_menu` with `pinned: true` is also [pinned to the Task menu](../Guide/Desktop.md#pinned-items), at the end. Removing the application unpins it. A new
version does not pin it again when the user has unpinned it. With a full Task menu it is left unpinned.

**Associations.** Each has `extensions` (without dots), `application` and `icon` (one PNG file, or the small and the large one). The application becomes
the [default](Associations.md) for them; after removing, the one before is again.

**Context menu.** Items as in [ContextMenu.yaml](../Guide/ContextMenus.md): `text`, `application`, `for`, `extensions`, `single`, `arguments`, `menu`.

The `application` of an association and of an item is a file of the setup (without it, `{name}.bxe`), since registering replaces what that
application has.

**PATH.** `path: true` puts `Apps\{Name}` in `path:` of `System\Startup.yaml`. The setup then calls
[`Desktop::PreferencesChanged()`](../API/Desktop.md), so that the applications on the desktop, like Explore, and what they start from then on have it without a restart.
A shell that is open already keeps its `PATH`. Without a desktop, as over SSH, it counts from the next start of TightOS.

**Startup.** Entries of [System\Startup.yaml](StartupFile.md): `name` (without it, the name of the application), `application`, `arguments`,
`directory`, `wait`, `enabled`. A new one goes before the first that the start waits for, like the desktop. An entry of the same name that this
application did not add is left as it is; one that it did add keeps being turned on or off as the user had it.

**Batch files** are run by the shell, in `Apps\{Name}`, and the setup waits. `after_install` runs last: when it fails (`exit /b 1`), the installation is
undone. `before_uninstall` runs before anything is removed, and removing goes on whatever it returns. Neither runs for what an upgrade takes away.

The compiler stops at a mistake, and warns about a `run_after`, an application of a shortcut or startup entry, or an icon, that nothing installs.

## The setup

A [Wizard](../Controls/Wizard.md) of three pages: what it is, with the license (*Next* or *Agree*); the options (*Install*); and *Run* and
*Open the readme* (*Finish*). The title is `Setup - {name} {version}`, and the title bar and the task bar have the `icon` of the script.

`{Name}-Setup.bxe /silent` installs right away, with all shortcuts and without asking about the license. It has forms, so on a desktop the shell does not
wait for it, and what it prints is not seen. `\apps\addremove\addremove /remove {Name}` is the same for removing, and keeps the data.

A setup refuses to install when TightOS is older than `requires`, when the disk has too little room, and to install over a directory or application that no setup installed, and while the application runs. A new installation that fails is
undone. Installing again over an installed application replaces it: files, shortcuts and registrations that the new version does not have are
deleted.

## What is written

| File | |
|---|---|
| `Apps\{Name}\Uninstall.yaml` | Each thing that the setup did, written when it is done: `file`, `kept`, `shared` (a file outside) or `directory` with its path, and `association`, `icon`, `menu`, `path`, `startup`, `before` and `pin` |
| `Apps\Explore\InstallLog.yaml` | The installed applications: `name`, `version`, `publisher`, `website` and `uninstall`, the path of the file above |

Removing undoes what `Uninstall.yaml` has, registrations first. It only deletes in `Apps\{Name}`, in the directories of the shortcuts, the `shared` files, and empty directories that it made. Without *Also delete its data*,
kept files and files that the application made stay, and `Uninstall.yaml` stays with them, so that a setup can install there again.

## From code

`#include "Common/Setup/Setup.h"`, and name `Setup StartupFile FileTools Associations Trash Zip Forms Imaging Fonts Zlib Text` in the project.

| Function | |
|---|---|
| `bool Setup::Compile(const char *sScript, const char *sStub, char *sOutput, SETUPMESSAGE Message, void *pUser, char *sWhy)` | Makes a setup file. `sStub` is the application in front, `NULL` for `SetupStub`. With `""` in `sOutput` it is `{Name}-Setup.bxe` next to the script, and `sOutput` gets that. Paths are complete |
| `bool Setup::ListInstalled(SETUPINSTALLED **ppOut, uint *pCount, char *sWhy)` | The installed applications. `free()` `*ppOut` |
| `bool Setup::Remove(const char *sName, bool bData, SETUPPROGRESS Progress, void *pUser, char *sWhy)` | Removes one, with `bData` also its data |
| `void Setup::DirectoryOf(const char *sName, char *sOut)` | `Apps\{Name}` |

`sWhy` has room for `SETUP_WHY_SIZE` characters, paths for `APPLICATION_MAX_PATH`.

A `SetupPackage` is a setup file that is opened, to install it:

| Member | |
|---|---|
| `SetupPackage(void)`, `~SetupPackage(void)` | |
| `bool Open(const char *sPath, char *sWhy)` | Reads it |
| `const SETUPINFO *Info(void)` | Name, version, publisher, website |
| `const char *RunAfter(void)` | What can be started at the end, `""` for nothing |
| `const char *Readme(void)` | The installed readme, `""` for none |
| `const char *License(void)`, `uint LicenseLength(void)` | The license, `NULL` for none |
| `bool HasOptionalShortcuts(void)` | Whether the user can leave shortcuts out |
| `const char *Installed(void)` | The version that is installed, `""` for none |
| `void AskAbout(SETUPASK Ask, void *pUser)` | Asks about each file of `replace: ask` that is there already. Call it before `Install()`, which does not replace one without a yes |
| `bool Install(bool bOptional, SETUPPROGRESS Progress, void *pUser, char *sWhy)` | Installs, with `bOptional` also the optional shortcuts |

| Type | |
|---|---|
| `bool (*SETUPPROGRESS)(void *pUser, const char *sName, uint uDone, uint uTotal)` | The file that is next. `false` stops installing |
| `bool (*SETUPASK)(void *pUser, const char *sPath, const char *sVersion)` | May this file be replaced? `sVersion` is its version, `""` without one |
| `void (*SETUPMESSAGE)(void *pUser, const char *sText)` | A file or a warning of the compiler |
| `SETUPINFO` | `char sName[SETUP_TEXT_SIZE]`, `sVersion[SETUP_TEXT_SIZE]`, `sPublisher[SETUP_TEXT_SIZE]`, `sWebsite[APPLICATION_MAX_PATH]` |
| `SETUPINSTALLED` | `SETUPINFO Info`, `char sUninstall[APPLICATION_MAX_PATH]` |
