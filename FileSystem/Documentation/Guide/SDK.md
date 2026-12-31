# The SDK: applications made in TightOS

The SDK, the compilers and [Visual Dev](VisualDev.md) are not part of TightOS as it is installed: they come with `VisualDev-Setup.bxe`, see
[Setups](Building.md#setups-of-other-repositories). [Visual Dev](VisualDev.md) uses the SDK with projects and a form. This page is about what is in it, and how to use it from the command line.

An application with forms can be written and compiled in TightOS, without the source of TightOS. Everything for it is in `C:\Apps\VisualDev\Development`:

| Directory | What it is |
|---|---|
| `\Apps\VisualDev\Development\Includes` | The headers of the C library, [Newlib](../Libraries/Newlib.md), and in `c++` those of the C++ library |
| `\Apps\VisualDev\Development\Includes\TightOS` | The headers of TightOS: the [API](../API/README.md), [Forms](../Forms/README.md) and the other [libraries](../Libraries/README.md) |
| `\Apps\VisualDev\Development\Includes\Newlib` | Headers that add to those of the C library for TightOS. The compilers look here first |
| `\Apps\VisualDev\Development\Libraries` | [What is linked into an application](../Libraries/Binutils.md#the-files-for-linking) |
| `\Apps\VisualDev\Development\Compilers` | The parts of [`gcc`](../Libraries/GCC.md) and [`tcc`](../Libraries/TinyCC.md) that they start and read themselves, and [clangd](../Libraries/Clangd.md) for editors |
| `\Apps\VisualDev\Development\Examples` | Applications to start with |
| `\Apps\VisualDev\Development\SDK.rsp` | The options for `g++`, with all libraries of TightOS |
| `\Apps\VisualDev\Development\Games.rsp` | The same, with [Game](../Libraries/Game.md), [Game3D](../Libraries/Game3D.md) and [Cards](../Libraries/Cards.md) too. What is built with them runs where the games or Visual Dev are installed |

**Do not put your own files in it.** [`install`](Installing.md#on-a-hard-disk) writes all files of it again, also the ones that you
changed, like the examples. The build makes this directory, it is not in git.

The commands themselves, like `g++`, are in `\Apps`. The libraries that applications share when they run are in `\System\Libraries`: an application needs those, also
on a disk without `Development`.

## The first application

Copy the example, compile it, and start it on the [desktop](Desktop.md):

```bat
md \Projects\Hello
copy \Apps\VisualDev\Development\Examples\Hello\*.* \Projects\Hello
cd \Projects\Hello
Build.bat
Hello
```

This is all that `Build.bat` does:

```bat
g++ Hello.cpp @\Apps\VisualDev\Development\SDK.rsp -o Hello.bxe
```

`SDK.rsp` comes after the source, because the linker only takes a library that something before it uses. The application then has only the libraries that it needs.

## The headers

```cpp
#include <stdio.h>
#include <string>

#include <TightOS/API.h>
#include <TightOS/Forms/Forms.h>
```

| Header | What it has |
|---|---|
| `<TightOS/API.h>` | The whole [API](../API/README.md), and the functions for [text](../API/Text.md) |
| `<TightOS/Forms/Forms.h>` | [Forms](../Forms/README.md) and controls, with the API |
| `<TightOS/Imaging/Imaging.h>`, `<TightOS/SQLite/SQLite.h>`, ... | The other [libraries](../Libraries/README.md). The directories are those of `Source\Common` |

## Different from an application of `Source\Apps`

The pages of this documentation are for both. These are the differences:

| | `Source\Apps` | With the SDK |
|---|---|---|
| It starts in | `extern "C" int ApplicationMain(void)` | `int main()`, also with arguments |
| Headers | `"Common/Forms/Forms.h"` | `<TightOS/Forms/Forms.h>` |
| `printf()`, `malloc()`, `strlen()` | Those of TightOS | Those of the C library. `new` and `delete` use the same heap |
| Global objects with a constructor | Not possible | Work |
| C++ | C++98, without the C++ library | C++17 if there is no `-std`, with the C++ library |
| Exceptions | None | In your own code. One must not leave a function that a library calls, like the handler of an event |
| `dynamic_cast` and `typeid` | None | None: `SDK.rsp` has `-fno-rtti`, because the libraries do not have what they need. Without it, a class made from `Form` is a link error |

`tcc` only compiles C, so it can not use these headers.

An application only starts with the version of a library that it was linked with. After TightOS was updated, compile it again.

## In the source

`Source\Common\SDK`: `Library.txt` lists the headers that the build copies, `Include` has `API.h`, and `Options` has `SDK.rsp`. A new library belongs in both
lists. One in [another repository](Building.md#the-repositories) has a `Library.txt` of its own that copies its headers, like `Game`, which also has `Games.rsp`. A header that is deleted in the source also goes in `\Apps\VisualDev\Development\Includes`.

`HAS_C_LIBRARY`, in `Source\Common\Types.h`, is what lets the headers work together with a C library: what both have only comes from the C library then.
