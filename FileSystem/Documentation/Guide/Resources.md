# Resources and the version

`Resources.yaml` in the directory of the sources says what is built into an application, library or driver besides its code. The build, and Visual Dev in
*Project > Resources*, make `Resources.h` and `Resources.cpp` from it, next to it. Do not change those two.

```yaml
version:
  number: 1.0.0
  name: "Todo"
  publisher: "NetworkDLS"
  description: "A list of things to do."
  url: "https://github.com/me/Todo"
icon: [Icons/Todo_16.png, Icons/Todo_32.png]
images:
  Logo: Images/Logo.png
files:
  Help: Help.txt
strings:
  Welcome: "Hello!"
```

Paths are from the directory of `Resources.yaml`.

| Key | What the code has |
|---|---|
| `version` | See below |
| `icon` | Nothing, see [the icon](#the-icon-of-the-application) |
| `images` | `Resources::Logo`, a `Resource` with `GetImage()` |
| `files` | `Resources::Help`, a `Resource` with `Data()`, `Size()` and `Text()` |
| `strings` | `Resources::Welcome`, a `const char []` |

## The version

**Every application, every library that is a `.bxl` and every driver has one.** Without it, the build stops. Archives (`archive` in `Library.txt`) have
none: they are a part of what links them.

| Key | |
|---|---|
| `number` | `Major.Minor.Patch`, needed. For the code of others, that of its release |
| `name` | Needed |
| `publisher`, `description` | Can be left out |
| `url` | Where to read more, like the repository. Explore displays it in *Properties* as a link that opens in the Browser. Can be left out |

The number says which copy of a file is newer, so raise it when you change the file. It does not say what works together: that is the version of
TightOS and of the symbols, see [Compatibility](../Kernel/Compatibility.md).

- It is in the file itself, which [`FileVersion::Read()`](../API/Files.md#the-version-of-a-file) reads without starting it. Explore displays it in
  *Properties*, and a setup with [`replace: newer`](../Libraries/Setup.md) compares it.
- The code of an application or driver has it as `TOS_APP_VERSION`, `TOS_APP_NAME`, `TOS_APP_COMPANY` `TOS_APP_DESCRIPTION` and `TOS_APP_URL`
  from `Resources.h`. A library does not: a new number must not change its headers.

## The icon of the application

`icon` is one PNG file for each size, like 16 and 32 pixels. Explore, the desktop, the title bar and the taskbar display it.
