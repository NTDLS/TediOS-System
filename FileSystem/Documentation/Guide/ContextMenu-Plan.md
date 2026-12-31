# Plan: applications add items to the context menus

The items are listed in one file, `Apps\Explore\ContextMenu.yaml`. They appear in the right-button menu of files and directories, in
Explore and on the desktop. The applications are not searched: only this file is read.

## 1. The file

```yaml
items:
  - text: Open Cmd here
    application: Cmd
    for: [directory, empty]

  - text: Edit with Notepad
    application: Notepad
    for: [file]
    single: true
    arguments: "{file}"
```

| Key | Meaning | Without it |
|---|---|---|
| `text` | The text of the item. `&` marks its letter | The item is wrong |
| `application` | What to start, a name or a complete path | The item is wrong |
| `for` | Any of `file`, `directory`, `empty` (an empty place in a directory, or on the desktop) | `[file]` |
| `extensions` | Only for files with one of these extensions, like `[zip, 7z]` | All files |
| `single` | `true`: only when exactly one thing is selected | Any number |
| `arguments` | What the application gets, see below | No arguments |
| `menu` | The name of a submenu to put the item in. Items with the same name share it | In the menu itself |

In `arguments`:

| Placeholder | Is replaced by |
|---|---|
| `{file}` | The first selected path |
| `{files}` | All selected paths |
| `{directory}` | The directory that is displayed. For `empty`, or a single selected directory, that directory |

Paths are quoted where needed (`AddArgument`). The application is started **once**, with all of them, and `{directory}` is its current
directory. Arguments can be up to 1 MB, so many selected files are no problem.

## 2. Which items are shown

- Every selected file or directory must fit `for`, and every file must fit `extensions`. Otherwise the item is not there (hidden, not gray).
- They are a group of their own, after *Extract here* and *Add to zip*, in the order of the file.
- The item has the icon of its application.
- An item whose application is not installed is not shown. So the file can list applications that a system may not have, like Visual Dev.
- A file with a mistake: one gray item, *Mistake in ContextMenu.yaml*, so that the items do not just vanish.
- Not in: the Trash Bin, the menu of a disk in the tree, the menu bar of Explore, the taskbar and the Task menu.

The file is read each time a menu opens, like `Associations.yaml`: a change works at once.

### How an application adds its items

| Function | What it does |
|---|---|
| `bool AppMenus::Register(const char *sApplication, const AppMenuItem *pItems, uint uCount)` | Puts these items in the file, in place of the ones that the application had |
| `bool AppMenus::Unregister(const char *sApplication)` | Takes all items of the application out |

Both write the file again, without its comments, as *Open with* does with `Associations.yaml`. Packages will use them when they install and
uninstall. Editing the file by hand works too.

The file that ships is `FileSystem\Apps\Explore\ContextMenu.yaml` of TightOS-System. Other repositories can not have a file of that name of
their own, so their items are listed in it.

## 3. Code

Explore and the desktop already build these menus with the same class, `FileCommands` (`Common\FileTools`), so this is done once.

| Change | Where |
|---|---|
| Read and write the file, say which items fit a selection, start one | New `Common\FileTools\AppMenus.{h,cpp}` |
| `FILECOMMAND_APPLICATIONS`, part of `FILECOMMANDS_ITEM` and `FILECOMMANDS_EMPTY`; puts the items in when a menu opens | `FileCommands` |
| `void Remove(MenuItem *pItem)`, to take out the items of the last time. Deleting an item does not take it out of its menu | `ContextMenu` in `Forms\Menu` |
| The file of section 1 | `FileSystem\Apps\Explore` |

A form of another application that uses `FileCommands` with those sets gets the items too.

## 4. Documentation

The format goes on a page of its own for people who write applications, linked from `Guide\Applications.md`. `AppMenus` goes to
`Libraries\FileTools.md`, and `Remove` to the reference page of menus.

## 5. Checks, in Hyper-V

- A file, several files, a directory, an empty place, both in Explore and on the desktop.
- `extensions`, `single` and `menu`, with a temporary test file.
- Names with spaces, and 200 selected files.
- A file with a mistake, and an application that is missing.
- `Register` twice leaves one set of items, and `Unregister` leaves the others.
- Opening a menu repeatedly does not add the items twice.

## Not in this step

- *Extract here* and *Add to zip* stay built in. The archive application can take them over with its own file.
- No separators, icons of their own, or items that run inside Explore.
- Packages themselves. They only get the two functions that they need.
