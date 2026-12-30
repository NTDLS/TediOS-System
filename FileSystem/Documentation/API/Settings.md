# Settings

`API/AppSettings.h`. Whole numbers and short texts with a name that an application keeps on the disk, like settings, best times and the place of its form. They are in
`Settings.yaml`, [next to the application](#where-the-files-are).

```cpp
#include "Common/Application/API.h"
#include "Common/sprintf.H"

extern "C" int ApplicationMain(void)
{
	AppSettings Saved("Counter");			//Reads the file, if there is one.
	Saved.Set("starts", Saved.Get("starts") + 1);
	if(!Saved.Save())
	{
		printf("\nCan not save the settings.");	//Like on a CD.
	}
	printf("\nStarted %d times.", Saved.Get("starts"));
	return 0;
}
```

| Member | What it does |
|---|---|
| `AppSettings(const char *sApplicationName, const char *sFile = "Settings.yaml")` | Reads the file. The name is that of the application, without `.bxe`. `sFile` is for an application with more than one file of settings |
| `int Get(const char *sName, int iDefault = 0) const` | The value, or the default if it was never set |
| `void Set(const char *sName, int iValue)` | Changes it in memory |
| `const char *GetText(const char *sName, const char *sDefault = "") const` | The same for a text. It is valid until the next change |
| `void SetText(const char *sName, const char *sText)` | One line. The rest is cut off |
| `bool Save()` | Writes all of them. `false` if that was not possible |
| `static void AppSettings::GetPath(const char *sApplicationName, const char *sFile, char *sOut)` | The path of a file or directory of an application, like `Bookmarks.yaml`, also of [another one](#where-the-files-are). It does not have to exist. `sOut` has room for `APPLICATION_MAX_PATH` |

## Where the files are

What belongs to an application is next to it:

| The application | `Settings.yaml` of it | Another file, like `Log.txt` |
|---|---|---|
| `C:\Apps\Browser\Browser.bxe` | `C:\Apps\Browser\Settings.yaml` | `C:\Apps\Browser\Log.txt` |
| `C:\Services\SshServ.bxe` | `C:\Services\SshServ.bxe.yaml` | `C:\Services\SshServ.bxe.Log.txt` |
| `C:\Projects\Hello.bxe` | `C:\Projects\Hello.bxe.yaml` | `C:\Projects\Hello.bxe.Log.txt` |

So an application in a directory with its own name, like all [with forms](../Guide/Programming.md#where-files-go), has that directory for itself. Everywhere else the names
start with that of the application. `GetPath()` and all that use it, like `AppSettings`, `ServiceLog` and `SoundEffect`, do that: an application gives the short name.

With the name of another application, `GetPath()` gives the files of that one: `scp` uses the keys of `ssh`. If it is not there, they are next to this application.

Every application has files of its own, also when two of them need the same one. What all applications share is in [Preferences](Preferences.md).

`AppSettings` writes the file again from what it knows, so comments in it are lost. For a file that a person edits too, `SettingsFile` changes only the values:

```cpp
#include "Common/Application/API.h"

extern "C" int ApplicationMain(void)
{
	char sPath[APPLICATION_MAX_PATH];
	AppSettings::GetPath("Example", "Colors.yaml", sPath);
	const SETTING Changes[] = { { "back", "#306080" }, { "size", "12" } };
	return SettingsFile::Write(sPath, Changes, 2) ? 0 : 1;
}
```

| Member of `SettingsFile` | What it does |
|---|---|
| `char *Read(const char *sPath)` | The whole text, `delete []` it. `NULL` if it can not be read, or has more than `SETTINGSFILE_MAX_BYTES` (16384) |
| `bool Next(char **psText, char **psName, char **psValue)` | The next line "name: value" of the text. It puts zeros in the text. `false` after the last one |
| `bool Write(const char *sPath, const SETTING *pSettings, uint uCount)` | Changes these values, and adds the ones that are not there |
| `bool ParseColor(const char *sText, uint *pColor)` | `"#306080"` as `0x00306080`. `false` if it is something else |
| Member of `SETTING` | Meaning |
|---|---|
| `const char *sName`<br>`const char *sValue` | The name, and its new value as text |

| Constant | Value | Meaning |
|---|---|---|
| `APPSETTINGS_MAX_VALUES` | 32 | Names in one file |
| `APPSETTINGS_NAME_SIZE` | 32 | Characters of a name, with the zero at the end. Letters, digits and `_` |
| `APPSETTINGS_TEXT_SIZE` | 64 | Characters of a text, with the zero at the end |
