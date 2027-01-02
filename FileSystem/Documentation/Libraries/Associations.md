# Associations: which application opens a file

`System\Associations.yaml` says which applications open which files, and which icons they have. Desktop and Explore use it for every file that is not an application, and
Desktop not for shortcuts.

```yaml
associations:
  # Pictures
  - extensions: [png, jpg, jpeg, bmp]
    applications: [ImageView, Paint]

  # Sound
  - extensions: [wav]
    applications: [Player]

  # Markdown
  - extensions: [md]
    applications: [MarkDown, Notepad]

  # Projects and source, for Visual Dev
  - extensions: [vdsln, vdproj, c, cc, cpp, cxx, h, hh, hpp, inl, asm, s]
    applications: [VisualDev, Notepad]

  # Text files
  - extensions: [txt, log, ini, csv, json, yaml, xml, sh, lnk]
    applications: [Notepad]
```

- `extensions` are the ends of the names, without the dot. Capitals do not matter.
- `applications` are names found like the shell finds them (`PATH`, `.bxe` added), or complete paths. The first one that is there opens the file, so another
  order makes another one the default. They get the path of the file, in double quotes.
- One extension or one application can be without a list: `extensions: png`.

The first association that has the extension is used. To add one, add another `- extensions:` with its `applications:` below the others. The file is
read again each time something is opened, so a change works at once.

It is `System\Associations.yaml` on the disk of the application, or else the one on the disk that TightOS started from, `C:`, the CD or the boot
disk. It comes from `FileSystem\System` of the source. `install` does not replace one that is there.

[File Types](../Guide/Applications.md#filetypes), in the Task menu under *System*, changes all three lists of the file, and keeps its comments.

## The icons of files

```yaml
icons:
  - extensions: [png, jpg, jpeg, bmp]
    icon: [\System\Icons\FileTypes\Picture_16.png, \System\Icons\FileTypes\Picture_32.png]
```

Desktop, Explore, its Trash Bin and the file dialog display these for the files with the extensions. `icon` is one PNG file, or one for each size, the small one first.
A path that starts with `\` is on the disk of `Associations.yaml`. A file with another extension has a general icon, and so does one whose picture is
not there. Directories, applications and shortcuts are not in it: an application has its own icon, and a shortcut the one that
it names or that of what it opens. It is a list of its own: *Always use this app* does not change it. An application gets these icons with
[FileIcons](../Forms/FileIcons.md).

## The names of kinds of files

```yaml
types:
  - extensions: [txt]
    name: Text Document
```

`name` is what files with these extensions are called, like in a column *Type*. An application gets it with `FileAssociations::TypeName()`, which is `NULL`
for a kind without one.

## Open with

The menu of the right button of Desktop and Explore, and the File menu of Explore, have two items for it:

- *Open with* is a submenu with the applications for this kind of file, in this order. An application that is not there is gray, and so is the item when
  there are none.
- *Open with...* displays a form with the apps of all associations, those for this kind of file first. *Search for app* finds any other `.bxe` file.

A double click on a file that has no application displays the same form. So does one on a file when none of its applications are there, or when
`Associations.yaml` has a mistake, after a message that says what is wrong and on which line.

With *Always use this app* the choice goes into `Associations.yaml`: the app becomes the first one for the extension, and the applications that it
had stay in the submenu. The [comments](#comments) in the file stay. A file with a
mistake is not replaced, and nothing can be saved on a CD. The box is gray for files without an extension and for applications.

## Comments

Everything that changes the file, File Types, *Open with* and [setups](Setup.md), does it with [AssociationsFile](#associationsfile). Comments and the
entries that do not change stay as they are written. An extension whose settings change moves to an entry that has the same ones, or gets one of its own.

## In an application

Name `Forms Imaging Text Associations` in the [project](../Guide/Building.md#the-project-of-an-application). This opens a file like Explore does, and has the two items in a menu:

```cpp
#include "Common/Forms/Forms.h"
#include "Common/Associations/OpenWith.h"
#include "Common/sprintf.H"

class FilesForm : public Form {
public:
	FilesForm(void)
	{
		this->SetText("Files");
		this->SetClientSize(300, 160);
		this->Files.SetBounds(12, 12, 276, 136);
		this->Files.Add("C:\\System\\Startup.yaml");
		this->Files.Add("C:\\System\\Icons\\Computer_32.png");
		this->Files.ItemActivated.Add(this, &FilesForm::OnActivated);
		this->Files.SetContextMenu(&this->FileMenu);
		this->Add(&this->Files);

		this->OpenWith.AddTo(&this->FileMenu);
		this->OpenWith.Chosen.Add(this, &FilesForm::OnOpenWith);
		this->FileMenu.Opening.Add(this, &FilesForm::OnOpening);
	}

private:
	const char *Selected(void)
	{
		return (this->Files.SelectedIndex() >= 0) ? this->Files.ItemText(this->Files.SelectedIndex()) : NULL;
	}

	void OnActivated(Component *pSender)
	{
		char sApplication[APPLICATION_MAX_PATH];
		if(this->Selected() && OpenWithDialog::Find(this, this->Selected(), sApplication))
		{
			this->Start(sApplication, this->Selected());
		}
	}

	void OnOpening(Component *pSender) { this->OpenWith.SetFile(this, this->Selected()); }

	void OnOpenWith(Component *pSender) { this->Start(this->OpenWith.ApplicationPath(), this->OpenWith.File()); }

	void Start(const char *sApplication, const char *sFile)
	{
		char sArguments[PATH_ARGUMENT_SIZE] = "";
		uint uId;
		(void)AddArgument(sArguments, sizeof(sArguments), sFile);
		if(StartApplication(sApplication, sArguments, &uId) != PROCESS_EXITED)
		{
			MessageBox::Show(this, "It could not be started.", "Files", MB_OK, ICON_ERROR);
		}
	}

	ListBox Files;
	ContextMenu FileMenu;
	OpenWithMenu OpenWith;
};

extern "C" int ApplicationMain(void)
{
	FilesForm Main;
	return Application::Run(&Main);
}
```

### OpenWithDialog

| Member | What it does |
|---|---|
| `static bool OpenWithDialog::Find(Form *pOwner, const char *sFile, char *sOut)` | The application for a file: the one of `Associations.yaml`, or else the one that the user chooses. `false` if the user cancels |
| `static bool OpenWithDialog::Ask(Form *pOwner, const char *sFile, char *sOut)` | Always displays the form |

`sOut` gets a complete path, and needs room for `APPLICATION_MAX_PATH` characters.

### OpenWithMenu

| Member | What it does |
|---|---|
| `void AddTo(ContextMenu *pMenu)` | Adds the two items to a menu |
| `void SetFile(Form *pOwner, const char *sFile)` | Which file it is for, in `Opening` of the menu. `NULL` makes the items gray |
| `Chosen` | Event: the user chose an application |
| `const char *ApplicationPath()`<br>`const char *File()` | During `Chosen`: the complete path of the application, and the file |

The submenu has up to `OPENWITH_MAX_APPLICATIONS` (16) applications.

### FileAssociations

Reads and changes the file, without asking anything. `FileAssociations.h` only needs the library Text.

| Function | What it does |
|---|---|
| `bool Find(const char *sFile, char *sOut, char *sWhy)` | The application that a file opens with, as a complete path. `false` if there is none: `sWhy` has what is wrong, or is empty if there is just no application |
| `bool SetDefault(const char *sFile, const char *sApplication, char *sWhy)` | From now on this application opens all files with this extension. `false` with the reason in `sWhy` |
| `bool RemoveApplication(const char *sExtension, const char *sApplication, char *sWhy)` | Takes it out of those for the extension, like `txt`: the next one opens them again. `true` also when it was not there |
| `bool AddIcon(const char *sExtension, const char *sSmall, const char *sLarge, char *sWhy)` | The [icon](#the-icons-of-files) of these files, PNG files with complete paths, `sLarge` can be `NULL`. It goes in front of those that there are |
| `bool RemoveIcon(const char *sExtension, const char *sSmall, char *sWhy)` | Takes the icon with this small picture out again |
| `bool Load(DataDocument *pDocument, char *sWhy)` | The whole file, as a [DataDocument](Text.md). Empty when there is no file |
| `const char *TypeName(const DataDocument *pDocument, const char *sFile)` | What a file of this kind is called, from `types:`, `NULL` if it has no name |
| `const DataNode *ApplicationsFor(const DataDocument *pDocument, const char *sFile)` | The applications for a file, `NULL` if there are none |
| `const DataNode *FirstValue(const DataNode *pNode)`<br>`const DataNode *NextValue(const DataNode *pNode, const DataNode *pValue)` | Goes through them, whether it is one value or a list |
| `const char *ExtensionOf(const char *sFile)` | `txt` of `C:\Notes.txt` |
| `bool SameApplication(const char *sOne, const char *sOther)` | `Paint` and `C:\Apps\Paint\Paint.bxe` are the same |

`sWhy` needs `ASSOCIATIONS_WHY_SIZE` (512) characters.

### AssociationsFile

The file seen by extension, in `AssociationsFile.h`, for an application that changes more of it than the functions above do. Since 1.5.

| Member | What it does |
|---|---|
| `bool Load(char *sWhy)` | Reads the file. `false` with the reason in `sWhy` when it has a mistake: it is not to be saved then. When there is no file, it is empty |
| `bool Save(char *sWhy)` | Writes it, through a temporary file |
| `bool Changed()` | Another application changed the file since `Load()` or `Save()` |
| `const char *Path()` | The file |
| `bool Extensions(AssociationValues *pOut)` | All extensions that one of the three lists names, in small letters. `false` without memory |
| `bool Has(const char *sExtension)` | One of the lists has it |
| `bool Get(const char *sExtension, FileType *pOut)` | What the extension has. `false` without memory |
| `bool Set(const char *sExtension, const FileType *pNew)` | Changes all three lists to this. `false` without memory |
| `bool SetApplications(const char *sExtension, const AssociationValues *pApplications)` | Changes only `associations:`. Without values the extension leaves it |
| `bool AddIcon(const char *sExtension, const char *sSmall, const char *sLarge)` | An icon in front of those that there are. `sLarge` can be `NULL` |
| `bool RemoveIcon(const char *sExtension, const char *sSmall)` | Takes the icon with this small picture out, so the one behind it is displayed |
| `bool Remove(const char *sExtension)` | Takes the extension out of all three lists |

Only `Save()` writes the file.

### FileType

What one extension has.

| Member | What it is |
|---|---|
| `char sName[ASSOCIATIONS_NAME_SIZE]` | What its files are called, `""` for no name |
| `char sSmall[APPLICATION_MAX_PATH]`<br>`char sLarge[APPLICATION_MAX_PATH]` | The icons as they are written in the file, `""` for none |
| `AssociationValues Applications` | The first one opens the file |
| `bool Copy(const FileType *pFrom)` | Makes it the same. `false` without memory |
| `bool IsEmpty()` | It has none of these |

An extension has at most `ASSOCIATIONS_EXTENSION_SIZE` (64) characters with its null.

### AssociationValues

Texts in their order, like the values of `[a, b]`.

| Member | What it does |
|---|---|
| `uint Count()`<br>`const char *Get(uint uIndex)` | The texts. `""` past the end |
| `bool Add(const char *sValue)` | A copy at the end. `false` without memory |
| `void Remove(uint uIndex)`<br>`void Swap(uint uIndex, uint uOther)`<br>`void Clear()` | Changes the list |
| `bool Copy(const AssociationValues *pFrom)` | Makes it the same. `false` without memory |
| `bool IsSame(const AssociationValues *pOther)` | The same texts in the same order |
| `int Find(const char *sValue)` | Where it is, without capitals and without a dot in front. `-1` if it is not there |

### Constants of the form

Private, in `OpenWith.cpp`:

| Constant | Value | Meaning |
|---|---|---|
| `CLIENT_WIDTH`, `CLIENT_HEIGHT` | 400, 312 | The size of the form |
| `MARGIN` | 12 | Pixels at the sides |
| `BUTTON_WIDTH` | 88 | The width of OK and Cancel |
