@ECHO OFF
REM Builds one application, called by the Build.bat of each application:
REM   BuildApplication.bat <project, like Notepad.vdproj> [options]
REM   BuildApplication.bat <directory of the application> <name of the application, like Gcc for Gcc.bxe> [directories in Common that it also uses] [debug]
REM The project says everything: the libraries, and where the application goes. That is FileSystem\Apps of its repository, which has the place that it gets
REM on the disks of TightOS. The options are those of BuildProject.bat of TightOS-Build. With "debug" it is the Debug build, which goes to Obj\Debug\FileSystem. The second one is for the kernel (Kernel), and for applications with an
REM Application.txt, like the compilers. The application can also be in another directory than TightOS, see Building.md. ApplicationBuilder does the work, and
REM only compiles what has changed.
REM When BuildRepositories.bat builds everything, BUILD_LIST is the file that it collects the applications in.
IF DEFINED BUILD_LIST (
	>>"%BUILD_LIST%" ECHO %*
	EXIT /B 0
)
SETLOCAL
CALL "%~dp0Toolchain.bat"
IF NOT DEFINED TIGHTOS_BUILD SET TIGHTOS_BUILD=%~dp0..\..\..\TightOS-Build
SET APPLICATIONBUILDER=%TIGHTOS_BUILD%\Tools\Bin\ApplicationBuilder.exe
IF NOT EXIST "%APPLICATIONBUILDER%" CALL "%~dp0BuildTools.bat" || EXIT /B 1
SET LIST=%TEMP%\TightOS-%RANDOM%-%RANDOM%.txt
>"%LIST%" ECHO %*
"%APPLICATIONBUILDER%" "%~dp0..\.." "%LIST%"
EXIT /B %ERRORLEVEL%
