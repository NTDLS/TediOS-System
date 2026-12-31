@ECHO OFF
REM Builds the tools for Windows into Tools\Bin. The other batch files use them there:
REM   ApplicationBuilder.exe Compiles the kernel and the applications, for Build.bat and the Build.bat of each application.
REM   package.exe        Compiles a setup script into a setup file, see Documentation\Libraries\Setup.md.
REM   ImageBuilder.exe   Creates the CD and the USB image, for Images\Build.bat, and the disks for Bochs.
REM   RunHyperV.exe      Starts TightOS in Hyper-V, for Emulators\HyperV\Run.bat.
REM   RunVirtualBox.exe  Starts TightOS in VirtualBox, for Emulators\VirtualBox\Run.bat.
REM   SendFile.exe       Sends a file to TightOS over a serial port, for SendFile.bat.
REM   tft.exe            Copies files to and from TightOS over the network.
REM   FileTransfer.exe   The same with forms.
REM The first three are applications of TightOS, in Source\Apps. Tools\WindowsApi has the functions of TightOS that they use, for Windows. They need mingw-w64.
REM The others are in C#, in Tools\TOSTools.slnx, and need the .NET 10 SDK.
REM   BuildTools.bat            Builds all of them.
REM   BuildTools.bat builders   Only the first three: nothing else is needed to build TightOS and the setups.
REM Run it again after changing a tool, or one of the libraries BuildTools, CodeTools, FormFiles and Text. The other batch files only run it when their tool is missing.
SETLOCAL
CD /D "%~dp0"
CALL Source\Common\Toolchain.bat

IF NOT EXIST "%MINGW_HOME%\bin\g++.exe" (
	Echo mingw-w64 is missing: %MINGW_HOME%\bin\g++.exe, see "What you need" in FileSystem\Documentation\Guide\Building.md
	EXIT /B 1
)
SET PATH=%MINGW_HOME%\bin;%PATH%
IF NOT EXIST Tools\Bin MD Tools\Bin
IF NOT EXIST Tools\WindowsApi\obj MD Tools\WindowsApi\obj

REM Host.cpp is for the headers of Windows, and everything else for those of TightOS.
SET FLAGS=-m64 -std=gnu++98 -O2 -Wno-write-strings -fno-rtti -fno-exceptions
g++.exe %FLAGS% -c -o Tools/WindowsApi/obj/Host.o Tools/WindowsApi/Host.cpp || GOTO Failed
SET FLAGS=%FLAGS% -Wno-format -ffreestanding -fno-builtin -static -s -ISource
SET SHARED=Source/Common/BuildTools/*.cpp Source/Common/STDLib.cpp Source/Common/String.cpp Source/Common/float.cpp Source/Common/sprintf.cpp Tools/WindowsApi/Api.cpp Tools/WindowsApi/obj/Host.o
CALL :BuildNative ApplicationBuilder Source/Common/FormFiles/*.cpp Source/Common/Text/*.cpp Source/Common/Crypto/Sha256.cpp "Source/Common/CodeTools/Project.cpp Source/Common/CodeTools/Solution.cpp Source/Common/CodeTools/Json.cpp Source/Common/Application/API/FilePatterns.cpp" || GOTO Failed
CALL :BuildNative ImageBuilder Source/Common/SHA1/*.cpp || GOTO Failed
REM zlib is C, and compiled apart.
FOR %%F IN (adler32 crc32 deflate inffast inflate inftrees trees zutil) DO (
	gcc.exe -m64 -O2 -ffreestanding -fno-builtin -DZ_SOLO -c -o Tools/WindowsApi/obj/%%F.o Source/Common/Zlib/%%F.c || GOTO Failed
)
Echo Building Package...
g++.exe %FLAGS% -o Tools/Bin/package.exe Source/Apps/Package/Source/*.cpp Source/Common/Setup/SetupCompile.cpp Source/Common/Setup/SetupShared.cpp ^
	Source/Common/Zip/Zip.cpp Source/Common/Zip/ZipWriter.cpp Source/Common/Text/*.cpp Source/Common/Application/API/FilePatterns.cpp Source/Common/Crc32.cpp Tools/WindowsApi/Package.cpp ^
	Tools/WindowsApi/obj/adler32.o Tools/WindowsApi/obj/crc32.o Tools/WindowsApi/obj/deflate.o Tools/WindowsApi/obj/inffast.o Tools/WindowsApi/obj/inflate.o ^
	Tools/WindowsApi/obj/inftrees.o Tools/WindowsApi/obj/trees.o Tools/WindowsApi/obj/zutil.o %SHARED% || GOTO Failed
IF /I "%~1"=="builders" EXIT /B 0

WHERE dotnet >NUL 2>NUL
IF ERRORLEVEL 1 (
	Echo The .NET 10 SDK is missing: https://dotnet.microsoft.com/download/dotnet/10.0
	EXIT /B 1
)
CALL :Build RunHyperV\RunHyperV.csproj || GOTO Failed
CALL :Build RunVirtualBox\RunVirtualBox.csproj || GOTO Failed
CALL :Build SendFile\SendFile.csproj || GOTO Failed
CALL :Build FileTransfer\Cli\FileTransfer.Cli.csproj || GOTO Failed
CALL :Build FileTransfer\App\FileTransfer.csproj || GOTO Failed

Echo Build succeeded: the tools are in Tools\Bin
EXIT /B 0

:Failed
Echo.
Echo *** BUILD FAILED *** Close the tool first if it is running.
EXIT /B 1

REM ----------------------------------------------------------------------------------------------------------------------
REM Builds the application %1 of Source\Apps for Windows, with the sources of the libraries that it uses.
:BuildNative
Echo Building %1...
g++.exe %FLAGS% -o Tools/Bin/%1.exe Source/Apps/%1/Source/*.cpp %2 %3 %4 %~5 %SHARED%
EXIT /B %ERRORLEVEL%

REM ----------------------------------------------------------------------------------------------------------------------
REM Builds one project in C# as a single file in Tools\Bin.
:Build
Echo Building %~n1...
dotnet publish "%~dp0Tools\%~1" -nologo -v quiet -c Release -r win-x64 --no-self-contained -p:PublishSingleFile=true -p:DebugType=embedded -o "%~dp0Tools\Bin"
EXIT /B %ERRORLEVEL%
