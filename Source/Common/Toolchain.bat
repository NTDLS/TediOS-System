@ECHO OFF
REM Shared compiler settings, called by the Build.bat of each project.
REM
REM Toolchain locations:
REM   GCC 15.2 for x86_64-elf, for Windows: https://github.com/lordmilko/i686-elf-tools/releases
REM   NASM 3.02, win64: https://nasm.us
REM   GCC 15.2 for Windows itself, mingw-w64, only for BuildTools.bat of TightOS-Build: https://github.com/brechtsanders/winlibs_mingw/releases
IF NOT DEFINED GCC_HOME SET GCC_HOME=C:\tOSBuildTools\x86_64-elf-tools-windows
IF NOT DEFINED NASM_EXE SET NASM_EXE=C:\tOSBuildTools\nasm-3.02-win64\nasm-3.02\nasm.exe
IF NOT DEFINED MINGW_HOME SET MINGW_HOME=C:\tOSBuildTools\mingw-w64

SET PATH=%GCC_HOME%\bin;%PATH%
SET GXX=x86_64-elf-g++.exe
SET GCC=x86_64-elf-gcc.exe
SET LD=x86_64-elf-ld.exe
SET AR=x86_64-elf-ar.exe
SET STRIP=x86_64-elf-strip.exe

SET LDFLAGS=-m elf_x86_64
SET NASMFLAGS=-f elf64

REM Release is optimized, and Debug is not, except the files with "#pragma GCC optimize". Those need -finline: without it, GCC calls even the
REM smallest function for each pixel, whatever the pragma says. It changes nothing for the others. RELEASE_FLAGS and DEBUG_FLAGS are for the kernel, the
REM drivers and the libraries, after all other options. The projects of applications say it themselves.
REM   -fno-omit-frame-pointer          The kernel and the debugger find with it who called a function.
REM   -fno-strict-aliasing             Packets, sectors and tables are read as the structures that they have.
REM   -fwrapv                          Numbers that become too large start again, like the CPU does it.
REM   -fno-delete-null-pointer-checks  There is memory at address 0, and the kernel reads what the BIOS has there.
SET RELEASE_FLAGS=-O2 -fno-omit-frame-pointer -fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks
SET DEBUG_FLAGS=-O0 -g
SET CFLAGS=-m64 -std=gnu++98 -finline -Wno-write-strings -Wformat -ffreestanding -nostdlib -fno-builtin -fno-rtti -fno-exceptions

REM The kernel must not use the registers of the FPU and SSE, they belong to the application that was interrupted. And an interrupt uses
REM the stack right below the function that it interrupts, so that function can not keep anything there (the red zone).
SET KERNEL_CFLAGS=%CFLAGS% -mno-red-zone -mgeneral-regs-only -DKERNEL

REM The code of applications and libraries works at any address: the kernel decides where a library goes. The address of everything that can be in a
REM library comes from a table, which the kernel fills in. The linker takes the table out again for what is in the same file.
REM Only what is compiled for exceptions of C++ has tables for them (.eh_frame).
SET LIBRARY_FLAGS=-fpie -fno-plt -mno-direct-extern-access -fno-asynchronous-unwind-tables
SET CFLAGS=%CFLAGS% %LIBRARY_FLAGS%

REM A driver is a part of the kernel, but it can also be at any address.
SET DRIVER_CFLAGS=%KERNEL_CFLAGS% %LIBRARY_FLAGS%

REM C files are from others: zlib, SQLite and others. Z_SOLO is for zlib without a C library. ApplicationBuilder adds where
REM the headers of the C library are: in CRuntime, or in Newlib for what uses that.
SET C_FLAGS=-m64 -O2 %LIBRARY_FLAGS% -ffreestanding -nostdlib -fno-builtin -DZ_SOLO

REM The C files of the kernel (uACPI) follow the rules of its C++ files.
SET KERNEL_C_FLAGS=-m64 -O2 -ffreestanding -nostdlib -fno-builtin -fno-omit-frame-pointer -fno-strict-aliasing -mno-red-zone -mgeneral-regs-only -DKERNEL
