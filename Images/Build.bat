@ECHO OFF
REM Creates the bootable CD image TediOS.iso and the image for a USB stick TediOS.img:
REM   Build.bat [debug] [directories of repositories with other applications, like ..\..\TediOS-Games]
REM With "debug", they are in the directory Debug, and have what the Debug build made instead of the same files of Release. It is in Obj\Debug\FileSystem of
REM each repository. What the Debug build does not make, like clangd, is that of Release.
REM Both get everything in the directory FileSystem, at the same place: put a file there, and it is on the disks. Each of the others has
REM a FileSystem too, with its own part. All are combined, and no file can be in two of them. This one has at least:
REM   KERNEL.BIN     The kernel, from its Build.bat. The boot loader loads it, it is not an application.
REM   Apps           The applications, from the Build.bat of each. One with forms has a directory with its name, together with what it starts with, like
REM                  the shortcuts of Desktop. All others are in Utility, and the names of their files start with that of the application.
REM   System         The icons, where applications find them (Source\Common\Imaging\Icons.h), Startup.yaml, and in Libraries the
REM                  libraries that applications share, which are built together with the applications. In Drivers the drivers that
REM                  the kernel loads, from its Build.bat too.
REM   Development    The SDK: headers, compilers and what is linked into applications, for the compilers in TediOS.
REM   boot           The boot loaders for hard disks, which install writes to a disk: diskboot.bin for a BIOS and efiboot.bin for UEFI.
REM                  They are made here.
REM ImageBuilder writes the CD: ISO 9660, with names in lower case, and the USB stick: the Simple File System of TediOS,
REM like a hard disk after install. The CD allows fewer names, without spaces for example: it is made without those files, with a warning.
REM Set USB_SIZE to make the USB image larger, in MB. GCC and clangd need most of it.
SETLOCAL

CALL "%~dp0..\Source\Common\Toolchain.bat"

SET IMAGES=%~dp0
SET BUILT=FileSystem
SET OUTPUT_DIRECTORY=
IF "%USB_SIZE%"=="" SET USB_SIZE=288
IF /I NOT "%~1"=="debug" GOTO HaveConfiguration
SET BUILT=Obj\Debug\FileSystem
SET OUTPUT_DIRECTORY=Debug\
IF %USB_SIZE% LSS 384 SET USB_SIZE=384
SHIFT
:HaveConfiguration
SET REPOSITORIES=".."
SET PARTS="..\FileSystem"
SET OVER="..\%BUILT%"
:NextRepository
IF "%~1"=="" GOTO HaveRepositories
IF NOT EXIST "%~f1\FileSystem" (
	Echo There is no directory %~f1\FileSystem.
	EXIT /B 1
)
SET REPOSITORIES=%REPOSITORIES% "%~f1"
SET PARTS=%PARTS% "%~f1\FileSystem"
IF EXIST "%~f1\%BUILT%" SET OVER=%OVER% "%~f1\%BUILT%"
SHIFT
GOTO NextRepository
:HaveRepositories

CD /D "%IMAGES%" || EXIT /B 1
SET FILES=..\FileSystem
IF DEFINED OUTPUT_DIRECTORY SET PARTS=%PARTS% --over %OVER%
IF DEFINED OUTPUT_DIRECTORY IF NOT EXIST Debug MD Debug
SET EFI_FLAGS=-m64 -std=gnu++98 -O2 -Wall -ffreestanding -nostdlib -fno-builtin -fno-rtti -fno-exceptions -fno-stack-protector -fpie -fvisibility=hidden -mno-red-zone -mgeneral-regs-only
SET IMAGEBUILDER=..\Tools\Bin\ImageBuilder.exe
IF NOT EXIST "%IMAGEBUILDER%" CALL ..\BuildTools.bat builders || GOTO Failed

IF NOT EXIST "..\%BUILT%\KERNEL.BIN" (
	Echo The kernel has not been built yet.
	GOTO Failed
)
REM Each application that can be built must be there. The other way around, Build.bat removes applications that are gone.
FOR %%R IN (%REPOSITORIES%) DO CALL :CheckApplications "%%~R" "%%~R\Source\Apps" || GOTO Failed
FOR %%R IN (%REPOSITORIES%) DO CALL :CheckApplications "%%~R" "%%~R\Source\TestApps" || GOTO Failed

REM Temp\CD has the files that only the CD needs: its boot loaders.
IF EXIST Temp RD /S /Q Temp
MD Temp\CD\boot || GOTO Failed
IF NOT EXIST "%FILES%\boot" MD "%FILES%\boot" || GOTO Failed

Echo Assembling the boot loaders...
"%NASM_EXE%" -f bin -o Temp\Loader.bin Source\Loader.asm || GOTO Failed
"%NASM_EXE%" -f bin -iTemp/ -o Temp\CD\boot\cdboot.bin Source\CDBoot.asm || GOTO Failed
"%NASM_EXE%" -f bin -iTemp/ -o "%FILES%\boot\diskboot.bin" Source\DiskBoot.asm || GOTO Failed

Echo Compiling the boot loader for UEFI...
"%NASM_EXE%" -f elf64 -o Temp\EfiStart.o Source\EfiStart.asm || GOTO Failed
%GXX% %EFI_FLAGS% -c -o Temp\EfiLoader.o Source\EfiLoader.cpp || GOTO Failed
%LD% -T Source\EfiLoader.ld -o Temp\EfiLoader.elf Temp\EfiStart.o Temp\EfiLoader.o || GOTO Failed
x86_64-elf-objcopy.exe -O binary Temp\EfiLoader.elf Temp\CD\boot\bootx64.efi || GOTO Failed
"%IMAGEBUILDER%" efi "%FILES%\boot\efiboot.bin" Temp\CD\boot\bootx64.efi || GOTO Failed

Echo Creating the USB image...
"%IMAGEBUILDER%" usb %OUTPUT_DIRECTORY%TediOS.img %USB_SIZE% %PARTS% || GOTO Failed

Echo Creating the CD image...
"%IMAGEBUILDER%" cd %OUTPUT_DIRECTORY%TediOS.iso Temp\CD %PARTS% || GOTO Failed

Echo Cleaning...
RD /S /Q Temp

Echo Build succeeded: Images\%OUTPUT_DIRECTORY%TediOS.iso and Images\%OUTPUT_DIRECTORY%TediOS.img
EXIT /B 0

:Failed
IF EXIST Temp RD /S /Q Temp
Echo.
Echo *** BUILD FAILED ***
EXIT /B 1

REM ----------------------------------------------------------------------------------------------------------------------
REM Fails if an application of the repository %1 is not there. %2 is the directory with their directories. clangd takes long, so only its
REM own Build.bat builds it.
:CheckApplications
FOR /D %%A IN ("%~2\*") DO (
	IF /I NOT "%%~nxA"=="Clangd" IF EXIST "%%A\Build.bat" CALL :CheckApplication "%%A" "%~1" || EXIT /B 1
	IF /I "%%~nxA"=="Clangd" IF NOT EXIST "%~1\FileSystem\Development\Compilers\clang\bin\Clangd.bxe" Echo The images are without clangd: %%A\Build.bat has not built it yet.
)
EXIT /B 0

REM The application in the directory %1 has the name of its .vdproj file, or without one the name that Build.bat gives it, the word after "%~dp0". It is in a directory with its name in Apps
REM or Services, in Apps\Utility or in Services, of the repository %2, or where "output" in its Application.txt says. The Build.bat of several that belong together, like Visual Dev, only calls those in the directories below it.
:CheckApplication
SET OUTPUT=
SET NAME=
FOR %%B IN ("%~1\*.vdproj") DO SET NAME=%%~nB
IF NOT DEFINED NAME FOR /F "usebackq tokens=1,3,4" %%B IN ("%~1\Build.bat") DO IF /I "%%B"=="CALL" IF NOT "%%C"=="%%*" SET NAME=%%D
IF NOT DEFINED NAME (
	CALL :CheckApplications "%~2" "%~1"
	EXIT /B
)
IF EXIST "%~1\Application.txt" FOR /F "usebackq tokens=1,2" %%B IN ("%~1\Application.txt") DO IF "%%B"=="output" SET OUTPUT=%%C
IF DEFINED OUTPUT IF EXIST "%~2\%BUILT%\%OUTPUT%\%NAME%.bxe" EXIT /B 0
IF NOT DEFINED OUTPUT FOR %%P IN (Apps\%NAME% Apps\Utility Services\%NAME% Services) DO IF EXIST "%~2\%BUILT%\%%P\%NAME%.bxe" EXIT /B 0
Echo %NAME% has not been built yet.
EXIT /B 1
