# Plan: Desktop becomes part of Explore

One application, `Apps\Explore\Explore.bxe`, with one source tree and one directory. It runs in two ways, each in its own process:

| Started as | What it is |
|---|---|
| `explore /desktop` | The desktop and the taskbar |
| `explore`, `explore <directory>`, `explore /select <path>` | A form that browses files, as today |

`Desktop.bxe`, `Source\Apps\Desktop` and `Apps\Desktop` go away. A browsing form that crashes or waits for a slow drive still leaves the desktop alone.
The kernel's desktop (`Desktop::GetInfo()` and the rest of that API) keeps its name: it is the window system, not this application.

## 1. Source

- Move the sources, forms and icons of Desktop to `Source\Apps\Explore`, and merge the two `Resources.yaml`. The project file lists no sources, so whether
  sub directories (`Desktop`, `Browse`) are compiled has to be checked first. Without them the files stay in one directory.
- One `ApplicationMain()`: with `/desktop` it does what that of Desktop does now, else what that of Explore does.
- The project is that of Desktop (`"system": true`, the same libraries, plus what only Explore links), with the name Explore.
- Desktop is about 6,500 lines and Explore 2,700. The code moves; it is not rewritten. Names that exist in both are found by the build.

## 2. Starting it

- `System\Startup.yaml`: the entry *Desktop* becomes `application: Apps\Explore\Explore.bxe` with `arguments: /desktop`.
- **Shell** (`CommandShell.cpp`): it knows the desktop by the file name `Desktop.bxe`, to not make it wait for a desktop. It has to look at the name *and*
  the argument `/desktop`. This is the one place where a mistake means no desktop at all.
- **Task menu** (`TaskMenu.cpp`): it leaves `desktop` out of the recent applications. Starting the desktop must not count as a use of Explore.
- A desktop that is running already: the message stays as it is.

## 3. The directory `Apps\Explore`

| Now in | File | In `Apps\Explore` |
|---|---|---|
| `Apps\Desktop` | `Settings.yaml` (preferences of the desktop and of files) | `Settings.yaml` |
| `Apps\Explore` | `Settings.yaml` (size and columns of a browsing form) | **`Browse.yaml`**, as the name is taken |
| `Apps\Explore` | `LastDirectory.yaml`, `TypedPaths.yaml` | unchanged |
| `Apps\Desktop` | `TaskMenu.yaml`, `Seen.yaml`, `Habits.yaml`, icon places, `Desktop\`, `TaskMenu\`, `Taskbar\` | unchanged |

- The paths are in `FileTools` (`DesktopSettings`, `ViewSettings`, `TaskMenuSettings`, `TaskPins`, `TaskSearch`), in `Forms\FileDialog.cpp` and in Desktop itself.
- **Other repositories** put their shortcuts into `Apps\Desktop\TaskMenu`: TightOS-Browser (1), TightOS-Games (18) and TightOS-VisualDev (1). They move to `Apps\Explore\TaskMenu`.
- There is no migration: the PCs that run TightOS are formatted and installed again.

## 4. Documentation

About 17 pages name Desktop or Explore. `Guide\Desktop.md` stays as the page about the desktop. `Guide\Applications.md`, `Running.md`, `Installing.md`,
`Building.md` and `Kernel\Boot.md` change paths and commands.

## 5. Checks, in Hyper-V

1. It starts into the desktop, and the taskbar, Task menu, pins, search and icons work.
2. *Computer* and a directory open browsing forms, each a process of its own. Opening the same directory brings its form to the front.
3. Ending a browsing process leaves the desktop. Ending the desktop leaves a shell, as now.
4. Preferences changes reach the desktop and open forms.
5. `explore` from Cmd, from the shell without a desktop, and `/select`.
6. The images of `BuildEverything.bat` have the shortcuts of the other repositories, and no `Apps\Desktop`.

## After this

Menu items that applications register, then packages, then the archive application. So that it is not mistaken for the directory `TaskMenu` (the Task menu),
the file of an application is `ContextMenu.yaml`, not `Menu.yaml`.
