# Setups

A setup is one file, `{Name}-Setup.bxe`, that installs an application to `Apps\{Name}` of the disk that TediOS started from.
[Add / Remove Programs](../Guide/Applications.md#addremove) removes it again.

It is made from a script, `{Name}.setup`, with [Setup Editor](../Guide/Applications.md#setupeditor) or with `package {Name}.setup [output]`. No
compiler for C or C++ is involved: the script is read, the files are zipped, and the zip file is put behind a copy of the application `SetupStub`.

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

Paths of files that go into the setup (`license`, `readme`, `icon`, `from`) are complete, or relative to the directory of the script.

**Files.** `from` is a file, a directory (everything in it, also its directories), `directory\*` (the same) or a pattern like `directory\*.wav` (the
files that fit it). `to` is a directory in `Apps\{Name}`. With `keep: true` a file that is there already is not replaced, and it stays when the
application is removed without its data.

**Shortcuts** go to `task_menu`, `taskbar` or `desktop`. Each has `name` and `application`, a file of the application or one that is installed. It can have
`arguments`, `icon`, `menu` (a submenu of the Task menu) and `optional: true`: the user can leave those out. A shortcut that is there already, and that
this application did not make, is not replaced.

The compiler stops at a mistake, and warns about a `run_after`, or an application or icon of a shortcut, that nothing installs.
`associations`, `context_menu`, `path`, `startup`, `after_install`, `before_uninstall` and `requires` are [planned](../Guide/Installer-Plan.md),
and not supported yet.

## The setup

Three pages: what it is, with the license (*Next* or *Agree*); the options (*Install*); and *Run* and *Open the readme* (*Finish*).

`{Name}-Setup.bxe /silent` installs right away, with all shortcuts and without asking about the license. It has forms, so on a desktop the shell does not
wait for it, and what it prints is not seen. `\apps\addremove\addremove /remove {Name}` is the same for removing, and keeps the data.

A setup refuses to install over a directory or application that no setup installed, and while the application runs. A new installation that fails is
undone. Installing again over an installed application replaces it: files and shortcuts that the new version does not have are deleted.

## What is written

| File | |
|---|---|
| `Apps\{Name}\Uninstall.yaml` | Each thing that the setup did, written when it is done: `file`, `kept` or `directory`, with its path |
| `Apps\Explore\InstallLog.yaml` | The installed applications: `name`, `version`, `publisher`, `website` and `uninstall`, the path of the file above |

Removing undoes what `Uninstall.yaml` has. It only deletes in `Apps\{Name}` and in the directories of the shortcuts. Without *Also delete its data*,
kept files and files that the application made stay, and `Uninstall.yaml` stays with them, so that a setup can install there again.

## From code

`#include "Common/Setup/Setup.h"`, and name `Setup Zip Zlib Text` in the project.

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
| `bool Install(bool bOptional, SETUPPROGRESS Progress, void *pUser, char *sWhy)` | Installs, with `bOptional` also the optional shortcuts |

| Type | |
|---|---|
| `bool (*SETUPPROGRESS)(void *pUser, const char *sName, uint uDone, uint uTotal)` | The file that is next. `false` stops installing |
| `void (*SETUPMESSAGE)(void *pUser, const char *sText)` | A file or a warning of the compiler |
| `SETUPINFO` | `char sName[SETUP_TEXT_SIZE]`, `sVersion[SETUP_TEXT_SIZE]`, `sPublisher[SETUP_TEXT_SIZE]`, `sWebsite[APPLICATION_MAX_PATH]` |
| `SETUPINSTALLED` | `SETUPINFO Info`, `char sUninstall[APPLICATION_MAX_PATH]` |
