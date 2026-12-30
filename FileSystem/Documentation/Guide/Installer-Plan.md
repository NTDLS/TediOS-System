# Plan: an installer, and Add / Remove Programs

Like Inno Setup, but much simpler. A script says what to install, compiling it gives one file, `{Name}-Setup.bxe`, and running that
installs into `Apps\{Name}\` of the system drive. Nowhere else: there is no choice of directory.

What is built, and how to use it, is in [Setups](../Libraries/Setup.md): stages 1, 2 and 4 of [the order](#7-order), with a wizard, a license, a readme
and icons, which this plan did not have yet.

## 1. The parts

| Part | What it is |
|---|---|
| `Common\Setup` | The library: reads a script, compiles it, installs, removes |
| `package` | The compiler as a command, on TediOS and on Windows |
| The setup stub | The application that a setup file starts with. The compiler adds a zip file with the files and the script to it |
| `AddRemove.bxe` | *Add / Remove Programs*: lists what is installed, and removes it |
| `SetupEditor.bxe` | Edits a script and compiles it |

`Apps\Install` installs TediOS itself, so none of these has that name.

## 2. The script

A YAML file, `{Name}.setup`. It says **what** is installed, not how: there are no statements, conditions or variables. The one way to run
code is a batch file after installing or before removing, which the shell runs.

```yaml
name: Snake
version: 1.2.0
publisher: NTDLS
website: https://example.com/snake
requires: 1.0                       # The oldest system that it runs on, see section 6.

files:                              # from: next to the script. to: in Apps\Snake.
  - from: Bin\Snake.bxe
  - from: Sounds\*
    to: Sounds
  - from: Settings.yaml
    keep: true                      # A file that is there is not replaced, and is left when asked.

associations:
  - extensions: [snk]
    application: Snake.bxe
    icon: [Snake_16.png, Snake_32.png]

context_menu:                       # As in ContextMenu.yaml.
  - text: Open with &Snake
    for: [file]
    extensions: [snk]
    arguments: '{file}'

shortcuts:
  task_menu: [{ name: Snake, application: Snake.bxe, menu: Games }]
  taskbar:   []
  desktop:   [{ name: Snake, application: Snake.bxe, optional: true }]   # A check box in the setup.

path: false                         # Add Apps\Snake to PATH, for applications of the shell.
startup: []                         # Entries of System\Startup.yaml, for services.
run_after: Snake.bxe                # Offered as "Start Snake" at the end.
after_install: ""                   # A batch file.
before_uninstall: ""                # A batch file.
```

Only `name`, `version` and `files` are required. `name` is also the directory, and `{Name}.bxe` in it is what TediOS finds by the name.

## 3. Installing

1. The setup shows name, version, publisher and website, the check boxes of optional shortcuts, and *Install*.
2. It stops when the application runs, when the disk has not enough room, or when the system is older than the application needs.
3. It writes `Apps\{Name}\Uninstall.yaml`, a log that gets each thing that it did, when it is done. When a step fails, what was done is
   undone with that list.
4. It adds the entry to `Apps\Explore\InstallLog.yaml`:

```yaml
applications:
  - name: Snake
    version: 1.2.0
    publisher: NTDLS
    website: https://example.com/snake
    uninstall: C:\Apps\Snake\Uninstall.yaml
```

**The same name installed again** is an upgrade: files with `keep: true` stay, files that the new version no longer has are removed.

## 4. Removing

The uninstall file is **data, not an application**. *Add / Remove Programs* reads it and takes away what it lists: files and the directories
that were made, shortcuts, associations (the one before is the default again), context menu items, `PATH` and startup entries. So there
is no uninstaller to copy, or that has to delete itself.

Files that the application made later, like its settings, are kept unless the user ticks *Also delete its data*.

*Add / Remove Programs* is in the Task menu. It has a list with name, version and website, and a button *Remove*.

## 5. The editor

`SetupEditor.bxe` is small: the script in a `ScintillaEditor` with YAML colors, *New* (a filled-in example), *Open*, *Save*, *Compile* and
*Run setup*, and a list of mistakes, each of which goes to its line.

## 6. What the system needs first

| Change | Why |
|---|---|
| `FileAssociations`: add and remove an application and an icon | It can only set the default now |
| `ZipWriter`: add a file under a given name | It uses the name of the file now |
| Which processes run from a directory | For step 2 of installing |
| A version number of the system | For `requires:`. With the ABI check off, an application built for another system can fail in odd ways |

`AppMenus::Register` and `Unregister` are there already.

## 7. Order

1. The library, `package` and the stub, with files and shortcuts. Install and remove work from the command line.
2. *Add / Remove Programs*.
3. Associations, context menu, `PATH`, startup entries, batch files, upgrades.
4. The editor.
5. `package` on Windows.

## Not in the first version

A choice of directory, components, a licence page, several languages, downloading, signing, and setups for one user only.
