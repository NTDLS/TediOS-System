# clangd

[clangd](https://clangd.llvm.org) knows C and C++ like a compiler: an editor asks it for completions, errors, definitions and descriptions. It is version 23.1.8, a part of LLVM. It is in
`\Development\Compilers\clang\bin`, not in `\Apps`, because an editor starts it, not a person.
[Visual Dev](../Guide/VisualDev.md#completing-code) does.

It compiles nothing. The compilers of TediOS are [`gcc`](GCC.md) and [`tcc`](TinyCC.md).

## Building it

It has 2,521 source files, more than all the rest of TediOS, so `Build.bat` in the root does not build it. It has its own, on the PC and in TediOS:

```bat
Source\Apps\Clangd\Build.bat
```

After that, only what has changed is compiled. `Build.bat` in the root keeps the `Clangd.bxe` that is there, and puts it on the images. Without one, the images are made
without it.

Like every application, it only starts with the versions of the libraries that it was linked with. When a header of the API or of [Newlib](Newlib.md) has changed,
`Build.bat` says that it has to be built again. Most of that is then only linking.

| Measured | Time |
|---|---|
| On a PC with 22 threads, the first time | 30 minutes |
| The same, when one file has changed. Most of it is linking | 26 s |
| In TediOS, in a virtual machine with 16 CPUs and 24 GB. All libraries too, with those of GCC | 47 minutes |

In TediOS it needs 2 GB on the disk, with the source. One process compiles on each CPU and needs up to 1 GB, so with less memory, use fewer CPUs.

Of the 2,498 object files of the library, 2,495 are the same in TediOS and on the PC, byte for byte. The other three have other instructions for the same thing, because
the compiler of the PC is a 32-bit application. GCC 15.2 as a 64-bit application gives the same machine code on the PC as in TediOS.

## Talking to it

It reads JSON from its standard input, and writes the answers to its standard output: the
[Language Server Protocol](https://microsoft.github.io/language-server-protocol/). Before each message is a line with its size:

```
Content-Length: 58

{"jsonrpc":"2.0","id":1,"method":"shutdown","params":null}
```

Start it with a [`PipedProcess`](../API/Applications.md), and give it a `ProcessInput` for the questions. Not with `ssh`: `sshserv` does not send input to a command.
These options are useful:

| Option | What it does |
|---|---|
| `--log=error` | Its log is in the same pipe as the answers. This leaves only the errors |
| `--pch-storage=memory` | Keeps what it knows of the headers in memory instead of in `AppData\Clangd\Temp`. Completions then take about half the time |
| `--completion-parse=always` | Waits until the headers of a file are read. Without it, the first answers are only words of the file itself |
| `--use-dirty-headers` | A header that the editor has open is read as it is there, not from the disk |

It finds its own headers, `stddef.h` and the others, in `..\lib\clang\23\include`, from the directory that it is in.

The options for the compiler come from a file `compile_flags.txt` in the directory of the source or above it, with one option on each line. For an application
with a `main()`:

```
--target=x86_64-elf
-std=gnu++17
-nostdinc++
-D_GNU_SOURCE
-D__TediOS__
-isystemC:/Development/Includes/c++
-isystemC:/Development/Includes/c++/x86_64-tedios
-isystemC:/Development/Includes/Newlib
-isystemC:/Development/Includes
```

An editor can also send the command of each file, like Visual Dev does with those of its projects: `workspace/didChangeConfiguration`, with
`compilationDatabaseChanges` in the `settings`. Its paths have `/`.

For one of `Source\Apps`, use `-std=gnu++98` and `-ffreestanding` too, as in `Source\Common\Toolchain.bat`.

## What is different in TediOS

- Paths are like those of Windows, `C:\Apps`, and capitals do not matter in the names of files.
- There is no index on a server, and no other processors than x86.

What was changed in the source, and how to update it, is in `Source\Common\Llvm\README.txt`.
