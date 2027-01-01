# Items in the context menus

An application can have items in the right-button menu of files and directories, in Explore and on the desktop. They are all listed in one
file, `Apps\Explore\ContextMenu.yaml`. It is read each time a menu opens, so a change works at once.

```yaml
items:
  - text: 'Open Cmd &here'
    application: Cmd
    for: [directory, empty]

  - text: 'Edit with &Notepad'
    application: Notepad
    for: [file]
    extensions: [txt, md, html, htm]
    single: true
    arguments: '{file}'
```

| Key | Meaning | Without it |
|---|---|---|
| `text` | The text of the item. `&` marks its letter | The item is wrong |
| `application` | What to start, a name or a complete path | The item is wrong |
| `for` | Any of `file`, `directory`, `empty` (an empty place in a directory, or on the desktop) | `[file]` |
| `extensions` | Only for files with one of these extensions, like `[zip, 7z]` | All files |
| `single` | `true`: only when exactly one thing is selected | Any number |
| `arguments` | What the application gets, see below | No arguments |
| `drag` | `true`: the item is in the menu after a drag with the right button, instead of the menu of a click. `for` and `extensions` are about what is dragged, and `{directory}` is where it was dropped | A click |
| `menu` | The name of a submenu to put the item in. Items with the same name share it | In the menu itself |

In `arguments`:

| Placeholder | Is replaced by |
|---|---|
| `{file}` | The first selected path |
| `{files}`, as a word of its own | All selected paths |
| `{directory}` | The directory that is displayed, or the selected directory when it is the only thing selected |

Each path is one argument, with quotes where it needs them. The application is started once, with all of them, in the directory of
`{directory}`.

## Which items a menu has

- Every selected file or directory has to fit `for`, and every file `extensions`. An item that does not fit is not there.
- An item whose application is not installed is not there either.
- They are a group of their own, in the order of the file, with the icon of their application.
- A mistake in the file, or an item without `text` or `application`, or with another word in `for`: there is a gray item
  *Mistake in ContextMenu.yaml*.
- The Trash Bin, what is in it, disks in the tree of Explore, the taskbar and the Task menu have none.

A menu has at most 32 of them.

## From an application

`Common\FileTools\AppMenus.h` adds and removes the items of an application, see
[AppMenus](../Libraries/FileTools.md#items-of-applications).
