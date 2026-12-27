@ECHO OFF
REM Builds one application, called by the Build.bat of each application:
REM   BuildApplication.bat <directory of the application> <name of the application, like Notepad for Notepad.bxe> [directories in Common that it also uses]
REM The application goes to FileSystem\Apps of its repository, which has the place that it gets on the disks of TediOS.
REM Like "Forms" for the applications with forms, or "UI" for the older graphical applications. All applications get the application library
REM and "Common". The application can also be in another directory than TediOS, see Building.md. Kernel is the kernel. ApplicationBuilder does the work, and only compiles what has changed.
REM When BuildRepositories.bat builds everything, BUILD_LIST is the file that it collects the applications in.
IF DEFINED BUILD_LIST (
	>>"%BUILD_LIST%" ECHO %*
	EXIT /B 0
)
SETLOCAL
CALL "%~dp0Toolchain.bat"
SET APPLICATIONBUILDER=%~dp0..\..\Tools\Bin\ApplicationBuilder.exe
IF NOT EXIST "%APPLICATIONBUILDER%" CALL "%~dp0..\..\BuildTools.bat" builders || EXIT /B 1
SET LIST=%TEMP%\TediOS-%2-%RANDOM%.txt
>"%LIST%" ECHO %*
"%APPLICATIONBUILDER%" "%~dp0..\.." "%LIST%"
EXIT /B %ERRORLEVEL%
