# FileIcons: the icon of a file

`Forms/FileIcons.h`, and part of `Forms/Forms.h`. `FileIcons::Get()` gives the icon that a file has in lists and on the desktop, so that it looks the
same in every application. Desktop, Explore, its Trash Bin and the [file dialogs](Dialogs.md#openfiledialog-and-savefiledialog) use it.

## Example

```cpp
const int iItem = this->Files.Add("Notes.txt", NULL, ICON_FILE);
this->Files.SetItemImage(iItem, FileIcons::Get("C:\\Files\\Notes.txt", ICON_SIZE));
```

The `ICON_FILE` of the item is what shows when the file has no icon of its own. For a directory, add it with `ICON_DIRECTORY`.

## Which icon it is

| File | Icon |
|---|---|
| An application, `.bxe` | [Its own](../Guide/Resources.md#the-icon-of-the-application) |
| A [shortcut](../Guide/Desktop.md#shortcuts), `.lnk` | The one that it names, or else that of what it opens |
| Any other file | That of its extension in [Associations.yaml](../Libraries/Associations.md#the-icons-of-files) |

## Functions

| Function | What it does |
|---|---|
| `const Image *FileIcons::Get(const char *sPath, int iSize)` | The icon of the file at `sPath`, a complete path, `iSize` pixels if it has that size: `ICON_SIZE` (16) for lists, `ICON_LARGE_SIZE` (32). `NULL` if it has none, and for a directory. It is kept until the process exits: do not change or delete it |
