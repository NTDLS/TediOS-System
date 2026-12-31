# FormFiles: forms and resources as files

Reads and writes the files that [Visual Dev](../Guide/VisualDev.md) edits, and makes C++ from them: [`.form`](../Guide/Forms.md) files and [`Resources.yaml`](../Guide/Resources.md). `ApplicationBuilder`, Visual Dev and
`vdbuild` use it. An application that only displays forms does not need it.

In the [project](../Guide/Building.md#the-project-of-an-application): `Text BuildTools FormFiles`.

| Include | What it has |
|---|---|
| `FormFiles/FormFile.h` | `FormFile`: a form with its controls |
| `FormFiles/ResourceFile.h` | `ResourceFile`: the version, pictures, files, strings and icons of an application |
| `FormFiles/ControlTypes.h` | `ControlTypes`: which controls there are, with their properties and events |
| `FormFiles/CodeFile.h` | `CodeFile`: what both need to make C++ |

The build of TightOS on Windows uses the same: run `BuildTools.bat builders` after a change of it, see [the tools](../Guide/Building.md#the-tools).

## Example

Adds a button to a form, and makes its code:

```cpp
#include "Common/sprintf.H"
#include "Common/Application/API.h"
#include "Common/FormFiles/FormFile.h"

extern "C" int ApplicationMain(void)
{
	FormFile File;
	String Why;
	uint uLine;
	if(!File.Load("C:\\Projects\\Hello\\Source\\MainForm.form", &Why, &uLine))
	{
		printf("Line %u: %s\n", uLine, Why.Text());
		return 1;
	}
	FormItem Button;
	Button.Name = "CloseButton";
	Button.Type = "Button";
	Button.Set("Text", "&Close");
	Button.Set("Location", "20, 100");
	Button.Set("Click", "OnClose");
	File.Form.Children.Add(Button);

	if(!File.Save(&Why) || !File.Generate("", CODEOPTIONS(), &Why, &uLine))
	{
		printf("%s\n", Why.Text());
		return 1;
	}
	return 0;
}
```

A function that returns `false` has the reason in `*pWhy`, a whole sentence, and the line of the mistake in `*pLine`, 0 when it has none.

## FormFile

| Member | What it does |
|---|---|
| `bool Load(const String &Path, String *pWhy, uint *pLine)` | Reads it, and checks everything that it can without the resources |
| `bool Parse(const String &Path, const String &Text, String *pWhy, uint *pLine)` | The same with the text, like that of an editor |
| `bool Save(String *pWhy) const` | Writes it. The comments stay |
| `String Text() const` | What `Save()` writes |
| `void Start(const String &Path)` | Empty, for a new form |
| `bool Generate(const String &Resources, const CODEOPTIONS &Options, String *pWhy, uint *pLine) const` | Makes the header and the source, but only writes what is different. `Resources` is the path of `Resources.yaml`, empty without one. Images, icons and the names of other controls are checked here |
| `static bool IsFormFile(const String &Path)` | By its extension, `FORM_EXTENSION` (`.form`) |
| `String ClassName() const` | `MainForm`. The class that is made has `FORM_DESIGN` (`Design`) at its end |
| `String HeaderPath() const`<br>`String SourcePath() const` | The files that are made: `MainFormDesign.h` and `MainFormDesign.cpp` |
| `String Path`<br>`FormItem Form` | The file, and the form with everything on it |

| For a designer | What it does |
|---|---|
| `FormItem *Find(const char *sName)`<br>`const FormItem *Find(const char *sName) const` | A control, also one in a `Panel`, or a part like the item of a menu. `NULL` if there is none |
| `FormItem *ParentOf(const char *sName, uint *pIndex)` | What it is in, and its place there |
| `List<String> Names() const` | Of all controls and parts, each one before those in it |
| `static const CONTROLTYPE *TypeOf(const FormItem &Item)` | Its type, also for the form. `CustomType()` for a class of the application |
| `static bool IsDocked(const FormItem &Item)` | The form gives it its place, like the main menu |
| `static bool CheckValue(const PROPERTYTYPE *pType, const String &Value, String *pWhy)` | Can the property be that? |
| `bool CheckName(const String &Name, const String &Type, String *pWhy) const` | Can a control have this name? Not whether another one has it |
| `bool CheckHandler(const String &Name, const String &Event, String *pWhy) const` | The same for the function of an event |
| `static List<String> PartsOf(const String &Value, PROPERTYKIND eKind)`<br>`static String Joined(const List<String> &Parts, const char *sBetween)` | Takes a value that is a list apart, and puts it together |

| Member of `FormItem` | Meaning |
|---|---|
| `String Name`<br>`String Type` | `HelloButton` and `Button` |
| `bool bPart` | It is a part of a control, like a `MenuItem` |
| `String Include` | The header of a class that is not one of the Forms library |
| `String Base` | Only for the form: the class that it inherits from, empty for `Form` |
| `List<FormProperty> Properties`<br>`List<FormItem> Children` | What is set, and what is on it in the order of Tab, or its parts |
| `const FormProperty *Find(const char *sProperty) const`<br>`String Value(const char *sProperty) const` | One of them. `NULL`, or empty, if it is not set |
| `void Set(const char *sProperty, const String &Value)` | An empty value removes it |
| `uint uLine`<br>`String Comment`<br>`String Note`<br>`String ControlsComment` | Where it was in the file, the comments above and behind it, and the one above `Controls:` |

`FormProperty` has `Name`, `Value`, `uLine`, `Comment` and `Note`. A value that is in `[ ]` in the file is separated by `, `, but the texts of `Items` by a line break.

## ResourceFile

| Member | What it does |
|---|---|
| `bool Load(const String &Path, String *pWhy, uint *pLine)`<br>`bool Save(String *pWhy) const` | Reads and writes it. Only the comments at the start stay |
| `void Start(const String &Path)` | Empty, for a new file |
| `bool Generate(const CODEOPTIONS &Options, String *pWhy, uint *pLine) const` | Makes `Resources.h` and `Resources.cpp`, but only writes what is different. Also looks whether all files are there |
| `static bool IsResourceFile(const String &Path)` | By its name, `RESOURCES_FILE` (`Resources.yaml`). `RESOURCES_NAME` is `Resources` |
| `static String NameFor(const String &Path)` | A name from that of a file: `Open file_16.png` is `OpenFile` |
| `bool HasName(const char *sName) const` | Is there a resource with this name? |
| `static bool IsVersionNumber(const char *sText)` | Is it `Major.Minor.Patch`? |
| `bool HasVersion(void) const` | Does it have a `version`? |
| `String VersionNumber`<br>`String VersionName`<br>`String Publisher`<br>`String Description`<br>`String Url` | What [`version`](../Guide/Resources.md#the-version) says |
| `String FullPath(const String &Relative) const`<br>`String HeaderPath() const`<br>`String SourcePath() const` | The complete path of one of its files, and of what is made |
| `String Path`<br>`List<String> Icons`<br>`List<ResourceItem> Items` | The file, the icons of the application, and everything with a name. Paths are from the directory of the file, with `\` |

`ResourceItem` has `eKind`, which is `RESOURCE_IMAGE`, `RESOURCE_FILE` or `RESOURCE_STRING`, the `Name`, the `Value`, which is the path or the text, and `uLine`. `RESOURCE_COUNT` is how many kinds there are.

## ControlTypes

What a form can have. The names are those of the Forms library: the property `ReadOnly` is `SetReadOnly()`. A new control or property only needs a line in `ControlTypes.cpp`.

| Function | What it does |
|---|---|
| `uint Count()`<br>`const CONTROLTYPE *At(uint uIndex)` | The controls that can be on a form |
| `const CONTROLTYPE *Find(const char *sName)`<br>`const CONTROLTYPE *FindPart(const char *sName)` | A control, and a part like `MenuItem` or `TYPE_SEPARATOR` (`Separator`). `NULL` if there is none |
| `const CONTROLTYPE *FormType()`<br>`const CONTROLTYPE *CustomType()` | The form, and a class of the application |
| `List<const PROPERTYTYPE *> Properties(const CONTROLTYPE *pType)`<br>`List<String> Events(const CONTROLTYPE *pType)` | With those that all controls have |
| `const PROPERTYTYPE *FindProperty(const CONTROLTYPE *pType, const char *sName)`<br>`bool HasEvent(const CONTROLTYPE *pType, const char *sName)` | One of them |
| `List<String> OptionNames(const PROPERTYTYPE *pProperty)`<br>`String OptionConstant(const PROPERTYTYPE *pProperty, const char *sName)` | What a property can be, and the constant for the code |
| `bool IsColorName(const char *sName)` | `COLOR_CONTENT` and so on |
| `bool ReadShortcut(const String &Text, String *pName, String *pCode)` | `ctrl+s` is `Ctrl+S`, and `KEY_S, KEYMOD_CTRL` in the code |
| `bool IsReserved(const char *sName)` | A form has a member with that name |

| Member of `CONTROLTYPE` | Meaning |
|---|---|
| `const char *sName`<br>`const PROPERTYTYPE *pProperties`<br>`const char *sEvents` | Its name, its own properties in the order in which the code sets them, and its own events |
| `bool bContainer`<br>`bool bVisible` | Controls can be on it, and it has a place on the form |
| `const char *sWithout` | What it does not have of all that controls have |
| `const char *sParts`<br>`const char *sPart`<br>`bool bSeparators`<br>`uint uMaxParts` | What its parts are called in the file, their type, whether there can be lines between them, and how many there can be, 0 for any number |

| Member of `PROPERTYTYPE` | Meaning |
|---|---|
| `const char *sName`<br>`PROPERTYKIND eKind` | Its name, and what its value is |
| `const char *sOptions` | The names and constants to choose from |
| `const char *sDefault` | What the control has by itself, `NULL` if that is not always the same |

| `PROPERTYKIND` | In the file |
|---|---|
| `PROPERTY_TEXT`, `PROPERTY_CHARACTER` | `Hello`, and one character |
| `PROPERTY_LINES` | `[One, Two]`: an `Add()` for each |
| `PROPERTY_NUMBER`, `PROPERTY_PAIR` | `20`, and `[20, 60]` |
| `PROPERTY_BOOL`, `PROPERTY_CONSTRUCTOR`, `PROPERTY_START` | `true` or `false`: for a function, for the constructor, and to call `Start()` |
| `PROPERTY_COLOR` | `0xE0E0E0` or `COLOR_CONTENT` |
| `PROPERTY_OPTION`, `PROPERTY_FLAGS` | One of the options, and any of them: `[Left, Right]` |
| `PROPERTY_IMAGE`, `PROPERTY_ICON` | The name of an image in `Resources.yaml`, and the path of a `.png` file from the form |
| `PROPERTY_SHORTCUT` | `Ctrl+S` |
| `PROPERTY_CONTROL` | The name of a control of this form |

## CodeFile

`CODEOPTIONS` says for whom the code is. Without a change it is for a project of Visual Dev:

| Member | Meaning |
|---|---|
| `bool bSystem` | For the build of TightOS: `"Common/Forms/Forms.h"` instead of `<TightOS/Forms/Forms.h>` |
| `bool bLibrary` | For a library of it, whose headers are also in the SDK: `"../Forms/Forms.h"` |

| Function | What it does |
|---|---|
| `bool Read(const String &Path, String *pOut)`<br>`bool Write(const String &Path, const String &Text, String *pWhy)` | A whole file. `Write()` leaves a file that has this text already, so that nothing is compiled again |
| `String CommentsOf(const String &Text)` | The comments at the start of a yaml file |
| `String Quote(const String &Text, bool bCode = false)` | In `" "`, for yaml and C++. `bCode`: only for C++ |
| `String Replaced(const String &Text, char cFrom, char cTo)` | Another character for each one of these |
| `String Include(const char *sHeader, const CODEOPTIONS &Options)` | The line for `Forms/Forms.h` |
| `String EmbedPragmas()`<br>`String Embedded(const String &Name, const String &From)`<br>`String EmbedLine(const String &From)` | What is before the first file, an array with the bytes of a file, and only its `#embed` |
| `String ResourceValue(const String &Data)` | A `Resource` with that array |
| `bool IsLetter(char cChar)`<br>`bool IsDigit(char cChar)`<br>`bool IsName(const char *sText)` | For names in C++. `_` is a letter here |

`CODEFILE_LINE` is the line of `/` between the parts of a source.
