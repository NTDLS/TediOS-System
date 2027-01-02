# Desktop

`\Apps\Explore\Explore.bxe` with the argument `/desktop` is the desktop, in a process of its own next to the forms of [Explore](Applications.md#explore): icons on the background, and a taskbar with the Task button, a button for each form,
shortcuts and a clock. Its settings are files next to it, in `Apps\Explore`. That directory of the source goes to the CD and the USB stick, and
`install` copies it. Except for `Explore.bxe` itself, only the files that are not there yet: once installed they are yours to change.

| | |
|---|---|
| `Apps\Explore\Desktop` | Everything in it is an icon on the desktop. |
| `Apps\Explore\TaskMenu` | Everything in it is an item of the Task menu, a directory can be opened in *All applications*, also in directories (8 deep). |
| `Apps\Explore\Taskbar` | Everything in it is an icon on the taskbar, beside the clock. |
| `Apps\Explore\TaskMenu.yaml` | What is [pinned to the Task menu](#pinned-items). |
| `Apps\Explore\Recent.yaml` | The [recent applications and files](#recent-applications-and-files). |
| `Apps\Explore\Seen.yaml` | The items of `TaskMenu` that are not [new](#new-applications). |
| `Apps\Explore\Habits.yaml` | How often each thing was [chosen from the menu](#what-is-chosen-most-and-short-forms). |
| `Apps\Explore\Layout.yaml` | Where each icon is. Desktop writes it. |
| `Apps\Explore\Settings.yaml` | The color, the [wallpaper](#wallpaper) and the size of the desktop, and the [volume](#volume). |

The color is red, green and blue, each from `00` to `FF`, in quotes because `#` starts a comment. Desktop sees a change within two seconds:

```yaml
color: "#306080"
```

Files of known types are displayed without their extension, on the desktop and in [Explore](Applications.md#explore): `.lnk`, `.bxe`, and those of
`System\Associations.yaml`. With this, which [*Files*](#files) changes, they have the whole name of their file, and a shortcut does not
have the one that it says:

```yaml
hideExtensions: false
```

### Wallpaper

A picture over the color of the desktop, a PNG, JPEG or BMP file. [The tab *Wallpaper*](#preferences) chooses it, and it can be written in `Settings.yaml`:

```yaml
wallpaper: C:\Pictures\Logo.png
wallpaperMode: bottomRight
wallpaperOpacity: 35
```

| `wallpaperMode` | Position | |
|---|---|---|
| `fill` | Fill | Covers the whole desktop, what is too much is cut off. Its shape stays. The one without the setting |
| `fit` | Fit | All of it, as large as fits. Its shape stays |
| `stretch` | Stretch | The size of the desktop |
| `center` | Center | Its own size, in the middle |
| `tile` | Tile | Its own size, again and again from the top left |
| `bottomRight` | Bottom right | Its own size, in the corner |

TightOS comes with `\\Wallpaper\\TightOS for Dark.png`, in the middle, and `TightOS for Light.png` for a light color. A path that starts with `\\` is on the disk of
`Settings.yaml`.

Where the picture is transparent, and beside it, the desktop has its color. With `wallpaperOpacity`, 1 to 100, all of the picture is more transparent, so that
any picture can be a faint watermark. A picture can have up to 16 million pixels. Desktop sees a change of the settings or of the picture within two seconds.

### Hidden files

A file or directory with *Hidden* in its *Properties* is not displayed on the desktop, in its menus and in Explore. *Show hidden files and directories* on
[the tab *Files*](#files) displays them in gray, and is this setting:

```yaml
showHiddenFiles: true
```

It is no protection: everything else in TightOS, like the shell, still sees them.

The [Preferences](#preferences) form changes the color, and the size of the screen.

The size is in the same file, as the width and the height in pixels. A change that you make in the file counts the next time that Desktop starts:
*Exit to shell* in the Task menu (the arrow beside *Shutdown*), then `\apps\desktop\desktop`.

```yaml
resolution: 1600x1200
```

When the screen does not have this size, the desktop gets the largest one that fits in it, and says so in the console. `vidtest modes` lists the sizes
that the screen has. Without the setting, or when it can not be read, it is 1024 x 768. A size with 16 bits per pixel is a lot slower than one with 32.
An installed system keeps its own `Settings.yaml`, so add the line there.

## Preferences

*Preferences* is an application of its own, `Apps\Preferences`. It is in the Task menu, in the menu of the right button where the desktop is empty, and in the
View menu of Explore. *Apply* and *OK* change everything at once, in all open forms.

| Tab | What is on it |
|---|---|
| Appearance | The [theme](Themes.md), a color of your own for title bars and what is selected, the color of the desktop, and the [font](../Libraries/Fonts.md) of all forms with its size |
| Display | The sizes that the screen has |
| Mouse | The time between the clicks of a double click, with a place to try it, and the lines that a step of the wheel scrolls. A directory with your own [pointer shapes](../API/Mouse.md#pointer-shapes) |
| Clock | How the time and the date are displayed, with 9:05 on March 25 as the example, the time zone, and the summer time |
| Wallpaper | The [picture on the desktop](#wallpaper), its position and opacity, with a preview |
| Task menu | *Pinned items*: what is [pinned](#pinned-items), add, remove, rename and move. *Options*: the [options of the Task menu](#options-of-the-task-menu). *Search*: [what the search looks in](#searching) |

A color is one of the squares, or typed like `#306080`.

After another size of the screen, a question asks whether to keep it: without a click on *Keep* in 15 seconds the old one comes back, for when the new one can not be seen.
The applications keep running. Forms that would be off the screen move back onto it, and so do icons. `Layout.yaml` keeps the old places of the icons, for when the
larger size comes back.

The color and the size of the desktop are in `Apps\Explore\Settings.yaml`, and the rest is in `System\Preferences.yaml`, for [all applications](../API/Preferences.md). Only the lines
that change are written, so your comments in them stay. On the CD nothing can be saved.

### Files

How Explore and the desktop display and handle files. The settings are in `Apps\Explore\Settings.yaml`, see [ViewSettings](../Libraries/FileTools.md#what-the-user-wants-to-see).

| Setting | At first | What it does |
|---|---|---|
| *Hide extensions of known file types* | On | `Notes.txt` is displayed as `Notes`. Renaming keeps the extension |
| *Show hidden files and directories* | Off | Displays [those](#hidden-files) in gray |
| *Open items with a single click* | Off | Ctrl+click or a box still selects |
| *Ask before moving to the Trash Bin* | Off | Deleting for good always asks |
| *Open each directory in a new form* | Off | In Explore. A directory that another one has comes to the front |
| *Open in the directory that was displayed last* | Off | For Explore without a path |
| *Show the directory tree*, *Show the status bar* | On | In Explore |
| *Remember typed paths* | On | What is typed in the path bar of Explore. Turning it off deletes what was kept, and so does *Clear*, at once |

## Shortcuts

A shortcut is a text file with the extension `.lnk`, in YAML or JSON, that Desktop and Explore open (with
the library [FileTools](../Libraries/FileTools.md)):

```yaml
name: Computer          # What is displayed. Without it: the name of the file, without .lnk.
application: explore    # Needed. A name found like the shell finds it (PATH, .bxe added), or a complete path.
arguments: C:\Files     # For the application.
directory: C:\Files     # Its current directory. Without it: the one of Desktop.
icon: \Files\Mine.png   # The path of a PNG file, or [small, large].
```

A path in `file`, `application`, `directory` or `icon` that starts with `\` is on the disk of the shortcut,
so it works whichever letter that disk has. `arguments` are passed on as written.

`icon` is one PNG file, or one for each size like `icon: [Mine_16.png, Mine_32.png]`, and then the one that fits best is used: 16 pixels in small menus,
32 on the desktop, and on the taskbar the large one made smaller to 24. A path with a drive is complete, one that starts with `\` is on the disk of the
shortcut, and any other is next to it. TightOS comes with [a package of icons](../Libraries/Imaging.md#the-icon-package) to choose from:

```yaml
icon: [\System\Icons\Computer3_16.png, \System\Icons\Computer3_32.png]
```

Without `icon`, a shortcut displays the [icon that the application has itself](Resources.md#the-icon-of-the-application), and a general one if it has
none. One for a file has the [icon of its extension](../Libraries/Associations.md#the-icons-of-files). Explore displays the same icons.

A shortcut can also be for a file or a directory, which opens like it was double-clicked itself:

```yaml
file: C:\Files\Notes.txt
```

To make one, drag something with the right button to the desktop or in Explore, and choose *Create shortcut here*.

A shortcut is read again each time it is opened, so a change works at once. One that can not be read, or names nothing to open,
still displays, and says what is wrong when it is opened.

## What else can be there

These directories can have more than shortcuts:

| | Icon | Opens |
|---|---|---|
| A directory | `Folder` | Explore, in that directory. In the menu it is a submenu. |
| An application, `*.bxe` | `Form` | The application. |
| Any other file | `Document` | The application for its extension, see [Associations](../Libraries/Associations.md). |

Directories come first, then everything by the name that is displayed.

The right button on an icon of the desktop displays the same menu as in Explore: *Open* does the same as a double click, *Open with* has the applications for the
file, and *Open with...* any other one, see [Associations](../Libraries/Associations.md). For a shortcut that is the `.lnk` file itself, so Notepad edits it.

A shortcut also has *Open file location*, which displays the directory of what it opens in Explore, with that selected: the file or directory of `file`, or the
application of `application`. It is in that menu, in Explore and in the Task menu. Explore goes there in its own window.
The menu also cuts, copies, pastes, renames, deletes and zips, and *Copy name* and *Copy path* put the name of the file or its complete path on the clipboard as text. F2, Del, Ctrl+X, Ctrl+C, Ctrl+V and
Ctrl+Shift+C work without it. Where there is no icon, the menu has *Paste* and *New directory*, for that place. *Properties* (Alt+Enter) displays the type, the size and the
dates, and for a directory what is in it.

## The desktop

The icons are on a grid of cells of 88 by 84 pixels, in columns from the top left. A double click or Enter opens one.
An icon dragged with the mouse goes to the cell under its middle when it is released; an icon that was there swaps
with it. Escape while dragging puts it back.

Several icons can be selected, and are then opened, dragged, copied or deleted together:

| Input | What it does |
|---|---|
| Dragging where there is no icon | A box, which selects all icons that it touches. With Ctrl or Shift, the ones that were selected before stay |
| Ctrl+click | Adds an icon, or takes it out |
| Shift+click | Selects all between the last one and this one |
| Ctrl+A | Selects all |

Icons that are dragged together keep their places to each other.

Files can be dragged between the desktop and Explore. That moves them, with Ctrl it copies, and with the right button a menu asks. On a directory they go into it. A new
icon gets the place where it was dropped. `Layout.yaml` keeps the cell of each icon by the name of its file:

```yaml
icons:
  - file: "Computer.lnk"
    column: 2
    row: 3
```

A file that is not in it gets the first free cell, down the first column and then the next, and is added. A cell that
is off the screen at a smaller resolution is given again. Desktop looks at Contents twice a second, so a file that is
copied there, renamed or deleted displays at once; F5 reads everything again, also the taskbar, the menu and icons that have changed.

## The Trash Bin

What is deleted on the desktop or in Explore goes to the Trash Bin. Its icon is always on the desktop, and displays whether something is in it. It can be moved like the others.

| Input | What it does |
|---|---|
| Del, *Delete*, dropping files on the icon | Moves them to the Trash Bin, without a question |
| Shift+Del, *Delete for good...* | Deletes them at once, after a question |
| A double click on the icon | Displays what is in it: the name, the size, when it was deleted and where it was |
| *Restore* there, with one or more selected | Moves them back. When another file has the name by now, it asks |
| *Empty the Trash Bin...*, with the right button on the icon or on its directory | Deletes everything in it for good, after a question |

It is the directory `C:\Trash`, which Explore also displays that way. `trashDirectory` in [`System\Preferences.yaml`](../API/Preferences.md) changes that. What can not go there, like
when its disk can not be written, is only deleted after a question. The commands of the shell delete for good. Applications use the [same functions](../API/Trash.md).

## Keys

These work from any form:

| Keys | What they do |
|---|---|
| Alt+Tab | [Another form](#alttab) |
| Alt+F4 | Closes the active form |
| Print Screen, Windows+Print Screen | Copies a picture of the screen, or of the active form. [Paint](Applications.md#paint) pastes it with Ctrl+V |
| Ctrl+Shift+Esc | Task Manager |
| The Windows key | The [Task menu](#the-task-menu) |
| Windows+R | *Run...* |
| Windows+E | Explore |
| Windows+I | The [Preferences](#preferences) |
| Windows+D | Minimizes all forms, and displays them again the next time |
| Windows+M | Minimizes all forms |
| Windows+Left, Windows+Right | [Docks](#docking) the active form at that side |
| Windows+Up | Maximizes it |
| Windows+Down | Gives a maximized or docked form its own size again. Any other one is minimized |

### Alt+Tab

While Alt is held, the forms are next to each other like on a carousel, with the chosen one in the middle and its title below. Each Tab goes to the next one,
Shift+Tab, the arrows and the wheel also go back. Releasing Alt activates the form, and so does Enter, or a click on any of them. Esc leaves everything as it was. The first one after a
short Alt+Tab is the form that was used before this one. Minimized forms are at the end.

### Docking

A form that is dragged by its title to the edge of the screen docks there. While the mouse is at the edge, a colored area shows the place that the form gets when
the button is released:

| Where the mouse is | The form gets |
|---|---|
| The left or the right edge | That half of the desktop |
| Near a corner of these | That quarter |
| The top edge | All of it, it is maximized |

Dragging it away by its title gives it its old size back. Forms with a fixed size, like most dialogs, can not be docked.

## The Task menu

Pressing Task opens the menu, with a column of applications at the left and places at the right. Pressing Task again, Esc, or a click somewhere else
closes it. One click on an item opens it.

| Part | What it has |
|---|---|
| The left column | What is [pinned](#pinned-items), then below a line the [recent applications](#recent-applications-and-files) |
| *All applications* | Everything in `TaskMenu`. A directory opens and closes in the list. *Back* returns |
| *Search...* | [What is typed is searched for](#searching), the results are in place of the list, the best one marked: Enter opens it |
| The right column | *Computer*, *Desktop*, *Trash Bin*, *Preferences*, *Task Manager*, *Run...* and *Help*, which is this documentation |
| *Shutdown* | See [Ending the session](#ending-the-session). The arrow beside it displays *Restart* and *Exit to shell* |

The search box has the keys as soon as the menu is open, so just type. It looks in what is pinned, in all files of `TaskMenu`, also those in directories, and in the items of
the right column, *Restart* and *Exit to shell*, and [further](#searching). Names that start with what was typed come first, then those with a word that
does (`man` finds *Task Manager*), then the [short forms](#what-is-chosen-most-and-short-forms), then those that have it anywhere. Esc empties the box.

| Key | What it does |
|---|---|
| Up, Down | Marks the item above or below |
| Right | Displays the recent files of the marked item, opens the marked directory, else goes to the right column. On *Shutdown* it displays *Restart* and *Exit to shell* |
| Left | Goes back to the left column, or closes the directory |
| Enter | Opens what is marked |
| Shift+F10 | The menu of the right button, for the marked item |
| Esc | Empties the search box, goes back from *All applications*, or closes the menu |

With text in the search box, Left and Right move in it. Desktop reads the files of `TaskMenu` when it starts, so that the menu opens at once, and looks every
2 seconds whether they have changed.

The Windows key opens the menu from any form, with its first item marked for the arrow keys and Enter. Pressed again, it closes the menu.

### Pinned items

Applications, files, directories and shortcuts can be pinned. There are three ways:

- *Pin to Task menu* in the menu of the right button on an icon of the desktop or a file in Explore.
- Drag them onto Task.
- The right button on an item of *All applications* or of the search, or *Add...* on the tab *Task menu* of the [preferences](#preferences).

The right button on an item at the left has *Open*, *Pin to Task menu* or *Unpin from Task menu*, *Rename...*, *Move up*, *Move down*,
*Pin to taskbar* and *Properties...*. A pinned item can also be dragged up or down. *Rename...* only changes what the Task menu displays: an empty name
gives the name of the file again.

The list is `Apps\Explore\TaskMenu.yaml`. A path without a disk is in the directory of Explore. A pinned file that is not there is not displayed, and
stays in the list.

```yaml
pinned:
  - path: 'TaskMenu\Browser.lnk'
  - path: 'C:\Files\Notes.txt'
    name: 'My notes'
```

### Searching

The search first displays the 5 best matches of the menu. Below them, under headings, is what is not in the menu:

| Heading | What is found | How many |
|---|---|---|
| *Applications* | All applications in `Apps`, also those without an item in `TaskMenu` | 3 |
| *Preferences* | The tabs of the [preferences](#preferences), by their name or what is on them: `resolution` finds *Display* | 3 |
| *Files* | Files and directories in the searched directories, also in directories in them (6 deep) | 4 |

The searched directories are on the part *Search* of the tab *Task menu*: *Add...* and *Remove*. As TightOS comes they are `Desktop`, the icons of the
desktop, and `\Files`. A directory without a disk is in the directory of Desktop, one that starts with `\` on the disk of Desktop. The part also turns off
everything below the matches of the menu, or some of what the menu matches. Desktop reads the applications and files when the first letter is typed.

A path (`C:\Files`, `\Files`) that is there is the first result, *Open*. A directory opens in Explore, a file like a double click.

What starts with a command of the shell, an application or a batch file can also be run. With arguments, like `ping google.com`, *Run* is the first
result, else it is the last one. An application with forms starts, `notepad C:\Files\Notes.txt` too. Everything else runs in
[Cmd](Applications.md#cmd), at the root of the disk, and its form stays until a key is pressed.

### What is chosen most, and short forms

Among results that fit as well, what was chosen more often from the menu is first. `Apps\Explore\Habits.yaml` has the counts, up to 100 of them.
*Clear list* forgets them with the recent applications, and *None* for the recent applications counts nothing.

The first letters of the words of a name find it: `vd` finds *Visual Dev*, and `tm` *Task Manager*.

### Recent applications and files

Below what is pinned are the applications that were started last and are not pinned, 5 of them as TightOS comes. It does not matter how they
were started: every application that gets a button on the taskbar counts. *Remove from this list* in the menu of the right button takes one away.

An item whose application has recent files has an arrow at its right. A click on the arrow, or Right, displays up to 10 of them, the newest first,
and choosing one opens it with that application. A file is recorded when it is opened or saved with the [Open and Save forms](../Forms/Dialogs.md),
opened with the application by Explore or the desktop, or dropped on one of its forms. A file that is gone is not displayed.

Both are in `Apps\Explore\Recent.yaml`. *Clear list* on the tab *Task menu* of the preferences forgets them, and choosing *None* for the recent
applications records nothing. How an application records a file that it opens in another way: [recent files](../Forms/Dialogs.md#recent-files).

### New applications

An item that is put in `TaskMenu` has *New* at its right until it is opened, and so has each directory that it is in. It stops being new when it is
chosen, when its application is started in any way, or with *Dismiss "New"* in the menu of the right button. On a directory that dismisses all that is
in it. What is in `TaskMenu` the first time is not new. `Apps\Explore\Seen.yaml` has the items that are not new.

### Options of the Task menu

| Option | What it does | Line in `Settings.yaml` |
|---|---|---|
| *Recent applications* | None, 3, 5, 8, 10 or 15 of them | `taskMenuRecent: 5` |
| *Icons* | Large, or small with lower rows | `taskMenuSmallIcons: false` |
| *The large button* | *Shutdown*, *Restart* or *Exit to shell*. The arrow beside it displays the other two | `taskMenuShutdown: shutdown` |
| *Mark new applications* | See [New applications](#new-applications) | `taskMenuMarkNew: true` |
| *At the right* | Each place of the right column | `taskMenuComputer`, `taskMenuDesktop`, `taskMenuTrashBin`, `taskMenuPreferences`, `taskMenuTaskManager`, `taskMenuRun`, `taskMenuHelp` |
| *Search looks in* (part *Search*) | All applications, the recent ones, places and commands. What is pinned is always searched | `taskMenuSearchAll`, `taskMenuSearchRecent`, `taskMenuSearchPlaces` |
| *Also all installed applications, preferences and files* (part *Search*) | See [Searching](#searching) | `taskMenuSearchMore: true` |
| The searched directories (part *Search*) | With `;` between them | `taskMenuSearchFolders: Desktop;\Files` |

### The menus of the taskbar

| The right button on | Has |
|---|---|
| An empty place of the taskbar | *Preferences...*, *Task Manager*, *Show desktop* |
| Task | *Preferences...*, *Open the menu's directory* |
| The button of a form | *Restore*, *Minimize*, *Maximize*, *Close*, *Pin to taskbar* |
| A shortcut beside the clock | *Open*, *Unpin from taskbar* |

*Pin to taskbar* makes a shortcut in `Apps\Explore\Taskbar` for the application of the form. *Unpin from taskbar* deletes the shortcut. *Preferences...*
from these menus opens on the tab *Task menu*.
It works when it is released, and not after another key was pressed with it.

The taskbar has a button for each form of the applications that Desktop started, and of those that they started, like from
the command line of Cmd. A click activates the form, minimizes it when it is active, and displays it again when it is minimized.
A button is as wide as its title, up to 180 pixels. Without room for all of them the widest ones get smaller first.

The clock displays the time like `shortTime` in [`System\Preferences.yaml`](../API/Preferences.md), and follows a change within a second.

At the left of the clock is the [control center](#control-center), and then the shortcuts of `Apps\Explore\Taskbar`, up to 16, in the order of their names. One click opens one. Desktop looks at the
directory every second, so a shortcut that is copied there or deleted displays at once. Task Manager comes with TightOS.

### Ending the session

*Shutdown*, *Restart* and *Exit to shell* are in the Task menu, see [the large button](#options-of-the-task-menu). Each asks *Yes* or *No* first.

| Button | What it does |
|---|---|
| *Exit to shell* | Ends Desktop and goes back to the shell. The applications on it are closed at once: changes that are not saved are lost |
| *Restart* | Restarts the system |
| *Shutdown* | Turns the system off |

Before *Restart* and *Shutdown*, every form is asked to close, so Notepad asks about changes that are not saved. After 15 seconds, the system
[goes on anyway](../Kernel/HyperV.md#shutting-down).

## Icons of applications

An application can put an icon of its own beside the clock, at the left of that button, for example while it works with its form out of the way.
The mouse over it displays what it is doing, and what a click, a double click and the right button do is up to the application. See
[Form](../Forms/Form.md#display-and-close).

### Control center

One button beside the clock shows what the PC has: the network, a loudspeaker if there is somebody to hear it, and on a laptop the
battery. A click opens the control center, and another one, Esc or a click elsewhere closes it. It has only the parts for what is there:

| Part | What it does |
|---|---|
| *Wi-Fi* | Colored while connected, with the name of the network. A click opens [Wireless](Applications.md#wireless), `>` the properties of the network |
| *Ethernet* | Colored while connected. A click opens the properties of the network |
| Sun | The brightness of the screen |
| Loudspeaker | The volume. A click on the loudspeaker turns the sound off, or on again |
| Battery | How full it is, and the time that is left or that it is charging |
| Gear | [Preferences](#preferences) |

The wheel over the button changes the volume. The right button has *Properties...*, *Wi-Fi...*, *Copy IP address*, *Renew address*,
*Network status...* and *Mute or unmute*.

### Volume

This is the volume of the whole system, the one that `play volume` changes too. Desktop writes it to `Settings.yaml` when it has changed, as `volume` and `muted`, and sets it when
it starts. Where the sound goes is in [Sound](../API/Sound.md). There is a loudspeaker when there is a sound card with a driver, or a PC listens
through [`rdpserv`](Applications.md#rdpserv).

### Battery and brightness

The brightness can also be changed with the keys of a laptop, and shutting the lid turns the screen off. See [ACPI](../Kernel/ACPI.md).

Ctrl+C does not end Desktop. Alt+F1 goes to the shell, and `switch` there comes back.

What ships in `Apps\Explore\TaskMenu`, from the `FileSystem` of the source: Cmd, Explore and Notepad, Task Manager, `Accessories` with Calculator, Clock, ImageView, [MarkDown](Applications.md#markdown), Paint and [Player](Applications.md#player), `Tools` with [Startup](Applications.md#startup), [Wireless](Applications.md#wireless), and `Tests` with the form test. Setups add their own, like [SQL Studio](Applications.md#sql-studio), the [games](Applications.md#games) and [Visual Dev](VisualDev.md).

### Network

Its icon is a screen for a cable, bars by the signal for Wi-Fi, a red cross without a connection, and dim without a card.
*Network status...* shows the speed, the address, where it comes from, the mask, the gateway, the DNS servers, how many frames were sent and
received (in K above 1,000, then M) and the card. *Copy* puts the address on the clipboard.

*Properties...* sets DHCP or an own address, and up to two DNS servers of your own. *OK* writes [`System\Network.yaml`](Network.md) and uses it at once, so it
stays after a restart. A third DNS server in the file is kept. *Renew* asks DHCP again.

## The code

`Source/Apps/Explore/Source`: `Shortcut.cpp` reads the directories and the settings,
`Background.cpp` has the icons (`IconView`), `Taskbar.cpp` the taskbar, `TaskMenu.cpp` the Task menu, `TaskbarMenus.cpp` the menus of the taskbar, `HotKeys.cpp` the keys, `SwitcherForm.cpp` the carousel of Alt+Tab, `ControlCenter.cpp` the control center and its button, `Volume.cpp` the volume, `Power.cpp` the battery, `Network.cpp` the network, `EndSession.cpp` exiting, restarting and shutting down. Each form, like `RunForm` or `NetworkForm`, is in a `.h` and a `.cpp` with its name, The preferences are in `Source/Apps/Preferences`. Shortcuts, the menu for files and dragging them
are in the library [FileTools](../Libraries/FileTools.md). 

| Constant | Where | Value | Meaning |
|---|---|---|---|
| `CELL_WIDTH`, `CELL_HEIGHT` | `Background.cpp` | 88, 84 | The size of the place of an icon |
| `CHECK_INTERVAL` | `Background.cpp` | 500 | Milliseconds between looking at Contents |
| `TASKBAR_HEIGHT` | `Desktop.h` | 34 | Pixels |
| `KEEP_SECONDS` | `KeepForm.cpp` | 15 | Seconds until the old size comes back |
| `MAX_TASK_BUTTONS` | `Desktop.h` | 32 | Buttons of forms |
| `MAX_BUTTON_WIDTH`, `BUTTON_PADDING` | `Taskbar.cpp` | 180, 10 | Pixels of the widest button of a form, and beside its title |
| `MENU_INTERVAL` | `Taskbar.cpp` | 2000 | Milliseconds between looking at Menu |
| `MAX_SHORTCUTS` | `Desktop.h` | 16 | Shortcuts on the taskbar |
| `TASKBAR_ICON_SIZE`, `SHORTCUT_WIDTH` | `Taskbar.cpp` | 24, 32 | Pixels of an icon on the taskbar, and of its button |
| `MAX_MENU_DEPTH` | `Desktop.h` | 8 | Directories in directories in the Task menu |
| `TASKMENU_MAX_NODES` | `TaskMenu.h` | 256 | Files and directories of `TaskMenu` |
| `TASKMENU_MAX_HITS` | `TaskMenu.h` | 5 | Matches of the menu in a search |
| `MAX_APPS_FOUND`, `MAX_PAGES_FOUND`, `MAX_FILES_FOUND` | `TaskMenu.cpp` | 3, 3, 4 | What a search finds below them |
| `TASKINDEX_MAX`, `TASKINDEX_DEPTH` | `TaskSearch.h` | 3000, 6 | Files that are searched, and directories in directories |
| `TASKHABITS_MAX` | `TaskSearch.h` | 100 | Things that are counted |
| `MAX_PROCESSES` | `Desktop.h` | 32 | Applications that Desktop started and that still run |
