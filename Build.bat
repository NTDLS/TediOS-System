@ECHO OFF
REM Builds TightOS: the kernel, its applications and libraries. Each application can also be built on its own with its own Build.bat. The
REM applications and the kernel go to FileSystem, next to the files that are there already: that directory is what the disks of TightOS get.
REM The boot CD and the USB image are made by TightOS-Build, next to this directory.
REM   Build.bat          Compiles only what has changed, see Source\Apps\ApplicationBuilder.
REM   Build.bat debug    The Debug build instead of Release: not optimized, and with information for the debugger. It goes to Obj\Debug\FileSystem.
REM                      Both builds can be there at the same time.
REM   Build.bat clean    Compiles everything again. Also after debug: Build.bat debug clean
CALL "%~dp0Source\Common\BuildRepositories.bat" %* "%~dp0."
EXIT /B %ERRORLEVEL%
