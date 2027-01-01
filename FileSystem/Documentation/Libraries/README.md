# Libraries

Directories of `Source/Common` that an application can use, next to the [API](../API/README.md) that it always has. An application names them in its
[project](../Guide/Building.md#the-project-of-an-application), the `.vdproj` file:

```json
"linker": { "libraries": ["Forms", "Imaging", "Text"] }
```

| Library | What it does | Names in the project | Include |
|---|---|---|---|
| [Forms](../Forms/README.md) | Forms and controls | `Forms Imaging` | `Forms/Forms.h` |
| [Scintilla](../Controls/ScintillaEditor.md) | An editor for source code | `Forms Imaging Scintilla` | `Scintilla/ScintillaEditor.h` |
| [Imaging](Imaging.md) | Reads PNG, JPEG and BMP pictures, icons | `Imaging` | `Imaging/Imaging.h` |
| [Sound](Sound.md) | Plays WAV files | `Sound` | `Sound/SoundEffect.h`, `Sound/WaveFile.h` |
| [Fonts](Fonts.md) | TrueType fonts | `Forms Imaging Fonts` | `Fonts/Font.h` |
| [ImageWriter](Imaging.md#saving) | Saves pictures | `Imaging ImageWriter Zip Zlib` | `ImageWriter/ImageWriter.h` |
| [Text](Text.md) | Reads JSON, YAML and XML, writes JSON, regular expressions, converts UTF-8 and entities | `Text` | `Text/Text.h` |
| [Setup](Setup.md) | Makes, installs and removes setups | `Setup StartupFile FileTools Associations Trash Zip Forms Imaging Fonts Zlib Text` | `Setup/Setup.h` |
| [Zip](Zip.md) | Reads and makes zip files | `Zip Zlib` | `Zip/ZipReader.h`, `Zip/ZipWriter.h` |
| [SQLite](SQLite.md) | Databases in a file, with SQL | `SQLite` | `SQLite/sqlite3.h` |
| [Trash](../API/Trash.md) | Deleted files that can be restored | `Trash` | `Trash/Trash.h` |
| [DiskTools](DiskTools.md) | Checking and repairing disks, formatting them, installing TightOS | `DiskTools` | `DiskTools/DiskChecker.h`, `DiskTools/PhysicalDisks.h`, `DiskTools/Installer.h` |
| [CRuntime](CRuntime.md) | The C functions that code from others needs | Used by itself | `<string.h>` and the others, in `.c` files |
| [Newlib](Newlib.md) | The whole C library, for applications from others with a `main()` | `Newlib` | `<stdio.h>` and the others |
| [Binutils](Binutils.md) | What `as`, `ld`, `ar`, `strip` and `objcopy` share | `Binutils Newlib` | `bfd.h` |
| [LibStdCxx](GCC.md#the-c-library-in-the-build-on-the-pc) | The C++ library, for applications from others with a `main()` | `LibStdCxx Newlib` | `<string>` and the others |
| [Gcc, Gmp](GCC.md) | What the parts of the compiler share | `LibStdCxx Gcc Gmp Newlib` | None |
| [Llvm](Clangd.md) | What `clangd` consists of. Only built with it | `LibStdCxx Llvm Newlib` | None |
| [ICU](ICU.md) | Unicode, time zones and the formats of languages | `LibStdCxx ICU Newlib` | `unicode/*.h` |
| [FreeType, HarfBuzz](Graphics.md) | Fonts, and the shaping of text | `FreeType`, `HarfBuzz`, and what they use | `ft2build.h`, `hb.h` |
| [Png, Jpeg, Webp](Graphics.md) | PNG, JPEG and WebP pictures, for applications from others | `Png`, `Jpeg` or `Webp` | `png.h`, `jpeglib.h`, `webp/decode.h` |
| [WTF, JavaScriptCore](JavaScriptCore.md) | The JavaScript of WebKit | `ICU JavaScriptCore LibStdCxx Newlib WTF` | `JavaScriptCore/JavaScript.h` |
| [TccRuntime](TinyCC.md) | What code of the C compiler `tcc` calls | Used by `tcc` | None |
| [Game](Game.md) | Frames, held keys, sprites, math, several CPUs | `Forms Imaging Game` | `Game/Game.h` |
| [Cards](Cards.md) | Card games for one player | `Forms Imaging Game Cards` | `Cards/Cards.h` |
| [Game3D](Game3D.md) | 3D objects with textures and light | `Forms Imaging Game Game3D` | `Game3D/Game3D.h` |
| [Packets](Packets.md) | Messages over TCP, and servers | `Packets SHA1` | `Packets/Packets.h` |
| [Associations](Associations.md) | Which application opens a file | `Forms Imaging Text Associations` | `Associations/OpenWith.h` |
| [FileTools](FileTools.md) | The menu for files, dragging them, shortcuts, the Trash Bin, the properties of a disk | `Forms Imaging Text Associations FileTools` | `FileTools/FileCommands.h`, `FileTools/Shortcut.h` |
| [StartupFile](StartupFile.md) | What runs when TightOS starts | `Text StartupFile` | `StartupFile/StartupFile.h` |
| [FormFiles](FormFiles.md) | Reads and writes `.form` files and `Resources.yaml`, and makes C++ from them | `Text BuildTools FormFiles` | `FormFiles/FormFile.h`, `FormFiles/ResourceFile.h` |
| [CodeTools](CodeTools.md) | Asks `clangd` about C and C++, and reads `.vdproj` and `.vdsln` files | `Text BuildTools FormFiles CodeTools` | `CodeTools/CodeClient.h`, `CodeTools/Project.h`, `CodeTools/Solution.h` |
| [BuildTools](BuildTools.md) | Runs compilers, and knows what has changed. Texts, lists and paths for that | `BuildTools` | `BuildTools/Job.h`, `BuildTools/ObjectState.h`, `BuildTools/Files.h` |
| [Debugger](Debugger.md) | Breakpoints on lines, steps, call stacks and variables | `BuildTools Debugger` | `Debugger/Debugger.h` |
| [Web](Web.md) | Applications that make a page of the web server | `Web` | `Web/WebRequest.h` |
| [Http](Http.md) | Asks web servers for something, and is one | `Http Text Tls` | `Http/HttpClient.h`, `Http/HttpServer.h` |
| [UI](UI.md) | The whole screen, without forms | `UI` | `UI/Canvas.h`, `UI/Dialogs.h` |
| [TextUI](TextUI.md) | Full screen applications in text mode | `TextUI` | `TextUI/TextScreen.h` |
| [SHA1](Hashes.md) | SHA1 hashes | `SHA1` | `SHA1/SHA1.h` |
| [Crypto](Crypto.md) | Keys, signatures, encryption, SHA-256 and SHA-512 | `TweetNaCl Crypto` | `TweetNaCl/NaCl.h`, `Crypto/ChaCha20.h`, `Crypto/Sha256.h` |
| [Ssh](Ssh.md) | Commands and files on another system | `Ssh Text TweetNaCl Crypto` | `Ssh/SshLogin.h`, `Ssh/SftpClient.h` |
| [Tls](Tls.md) | Encrypted connections, like for HTTPS | `Tls` | `Tls/TlsConnection.h` |
| [ServiceLog](#the-log-of-a-service) | The log of an application in the background | `ServiceLog` | `ServiceLog/ServiceLog.h` |
| [ServiceLogin](#the-password-of-a-service) | The password that the clients of a server need | `ServiceLogin Text TweetNaCl` | `ServiceLogin/ServicePassword.h` |
| [Base64](Crypto.md#base64) | Bytes as text | Nothing | `Base64.h` |
| [CRC-32](Hashes.md#crc-32) | Checksums | Nothing | `Crc32.h` |
| [HttpText](Http.md#httptext) | Reads the headers and addresses of HTTP | Nothing | `HttpText.h` |

Paths for `#include` start with `Common/`.

Each is a file in `System\Libraries`, like `FORMS.BXL`, which all processes share: see [how libraries work](../Kernel/Libraries.md). A library can
use another one, that is found by itself. Still name all of them, as in the table: the build only links with those that are named.

## The log of a service

`ServiceLog` is for running processes in the background, like `webserv` and `sshserv`:

```cpp
ServiceLog Log("MyServer", true);		//MyServer.bxe.Log.txt next to it. With false, only the console.
Log.Write("Started", true);				//Adds the time. With false, not on the console.
Log.Flush(false);						//Call this often: it writes to the file about once a second.
Log.Flush(true);						//At the end: everything, now.
```

Several threads can use it. At 1 MB (`LOG_MAX_FILE`) the file becomes `LogOld.txt`, and a new one starts.

| Member | What it does |
|---|---|
| `ServiceLog(const char *sApplicationName, bool bFile)` | [Whose file](../API/Settings.md#where-the-files-are) it is, a text that has to stay |
| `void Write(const char *sText, bool bShow)` | A line, with the time. `bShow`: on the console too |
| `void Flush(bool bNow)` | To the file, but only when the last time is `LOG_INTERVAL` (1000) milliseconds ago. With `bNow` in any case |

Lines that wait have `LOG_BUFFER` (16384) bytes. When the file has more than `LOG_MAX_FILE` (1 MB), it becomes `LogOld.txt` and a new one starts.

## The password of a service

`ServiceLogin` is for a server with one password for everybody, like `sshserv` and `rdpserv`:

```cpp
ServicePassword Password("MyServer");	//MyServer.bxe.Password.yaml next to it, as a hash.
Password.Change("");					//Asks for a new one in the console. Or the text of it, for a startup file.
Password.IsSet();						//Do not start without one.
Password.Check(uIp, sPassword);			//Of a client at this address. Slower after each wrong one, up to 10 seconds.
```

Several threads can use `Check()`. It takes a while on purpose, so call it in the thread of the connection.

| Member | What it does |
|---|---|
| `ServicePassword(const char *sApplicationName)` | [Whose file](../API/Settings.md#where-the-files-are) it is, a text that has to stay |
| `bool IsSet() const` | There is a password. Nobody can log in without one |
| `bool Set(const char *sPassword) const` | Stores a hash of it. `false` if the file can not be written |
| `bool Check(uint uIp, const char *sPassword)` | Is it the password? Takes a good part of a second, on purpose, and longer after each wrong one from the same address. Any thread can call it |
| `int Change(const char *sPassword) const` | For `<application> password [text]` on the command line: asks for a new password if `sPassword` is empty, stores it, and displays how that went. Returns the exit code |

A password has `SERVICE_MIN_PASSWORD` (8) to `SERVICE_MAX_PASSWORD` (128) characters. It remembers the last `GUESS_ADDRESSES` (64) addresses that gave a wrong one.

## A library of your own

Make a directory in `Source/Common` with its `.h` and `.cpp` files, and name it in the projects of the applications. Nothing else has to be changed:
the build compiles every source in it, and makes `System\Libraries\NAME.BXL` of it. Two files of one library can not have the same name with another
extension.

- A global object must not have a constructor or destructor: nothing calls them, and the build stops with an error. Use a pointer, made when it is
  first needed. Only applications with [Newlib](Newlib.md) can have them, and a library with the line `constructors` below.
- Each process has its own copy of the global variables of a library.
- An application with another version of its headers can not use it. After a change in a `.cpp` file only, the new `.BXL` works with the
  applications that are there.

## Sources in several directories

Only the files in the directory itself are compiled. Code from others often has directories of its own, like [OpenSSL](Tls.md#openssl). `Library.txt` in the
directory of the library says where the rest is:

```
# Paths are from the directory of the library.
sources Original\library
include Original\include
define LIBRARY_CONFIG="Config.h"
```

| Line | What it does |
|---|---|
| `sources <directory> [options]` | Compiles the sources in it too, but not those in its directories. The options are for the compiler |
| `source <file> [options]` | Compiles that file. When its directory is there too, only the options are for this file |
| `exclude <file>` | Does not compile that one, because another file includes it |
| `include <directory>` | Where `#include` looks, in this order |
| `define <name>=<value>` | A macro |
| `option <option>` | An option for the compiler, after those of the libraries that it uses |
| `cpp-option <option>` | The same, but only for C++ |
| `constructors` | The library calls the constructors of its global objects itself, like `Start.cpp` of `Scintilla` does. Without this line, they are an error |
| `copy <directory or file> <directory of TightOS>` | Copies all its files to TightOS, like headers for `tcc`. A file that an earlier line copied stays |
| `copy-headers <directory> <directory of TightOS>` | Only the headers, and not those of the directories in it. `SDK` has these lines for [the SDK](../Guide/SDK.md) |

Except for `copy`, they are only for the files of this library, `.cpp` files too. An application can have the same lines in `Application.txt`, next to its `Build.bat`, which names the libraries then, like
[`as` and `ld`](Binutils.md) or [`tcc`](TinyCC.md). There, `output <directory of TightOS>` puts it somewhere else than in `Apps`, and
`link-option <option>` is an option for the linker.

A `source` line can also name an `.asm` file, which NASM assembles. The line `asm-option` gives it what it needs, like
`asm-option -DPIC -IJpeg\\Original\\simd\\nasm\\`: it gets none of the other options. Directories with `.asm` files are not searched for them.

A library can also change how its applications are built, like [Newlib](Newlib.md) and [Binutils](Binutils.md):

| Line | What it does |
|---|---|
| `separate` | Only what names it uses it. All other libraries are also found by themselves, when another one needs them |
| `user-include <directory>` | Where `#include <...>` looks, in the library and in the applications |
| `user-option <option>` | An option for the compiler, for the applications |
| `user-cpp-option <option>` | The same, but only for C++ |
| `user-sources <directory>` | Linked into each application |
| `uses <library>` | In another library: it needs this separate one |
| `archive [file in TightOS]` | There is no `.BXL`: what uses it gets its own copy of the parts that it needs. The file is for `ld` in TightOS |
| `on-demand` | Only the `Build.bat` of an application that names it builds it, like [clangd](Clangd.md). `Build.bat` in the root leaves the library and those applications out, and keeps what is there of them. Only one that could not start anymore, because another library has changed, is built again |

## Headers that are not described

Some headers are only for the library that they are in. Applications do not include them, so they have no reference: `Imaging/Inflate.h` and the readers of the formats, `Text/TextParser.h`, `CodeTools/Json.h`, `Zip/ZipFormat.h`,
`Ssh/SshTransport.h`, `Ssh/SshPacket.h`, `Ssh/SftpProtocol.h`, `FileTools/PropertyList.h` and `Scintilla/Bridge.h`. `*Design.h` and `Resources.h` are made by the build. The headers of others, like `sqlite3.h`, have their own documentation.
