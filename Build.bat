@ECHO OFF
REM Builds TightOS: the kernel, its applications and libraries, and then the boot CD and the USB image with only these. BuildEverything.bat does the
REM same with the repositories next to this one. Each application can also be built on its own with its own Build.bat. The applications and
REM the kernel go to FileSystem, next to the files that are there already: that directory is what the disks of TightOS get.
REM   Build.bat          Compiles only what has changed, see Source\Apps\ApplicationBuilder.
REM   Build.bat debug    The Debug build instead of Release: not optimized, and with information for the debugger. It goes to Obj\Debug\FileSystem, and
REM                      its images to Images\Debug. Both builds can be there at the same time.
REM   Build.bat clean    Compiles everything again. Also after debug: Build.bat debug clean
SETLOCAL

SET CONFIGURATION=
FOR %%W IN (release %*) DO IF /I "%%~W"=="debug" SET CONFIGURATION=debug
CALL "%~dp0Source\Common\BuildRepositories.bat" %* "%~dp0." || EXIT /B 1
CALL "%~dp0Images\Build.bat" %CONFIGURATION%
EXIT /B %ERRORLEVEL%
