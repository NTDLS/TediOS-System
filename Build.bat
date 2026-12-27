@ECHO OFF
REM Builds TediOS: the kernel, its applications and libraries, and then the boot CD and the USB image with only these. BuildEverything.bat does the
REM same with the repositories next to this one. Each application can also be built on its own with its own Build.bat. The applications and
REM the kernel go to FileSystem, next to the files that are there already: that directory is what the disks of TediOS get.
REM   Build.bat          Compiles only what has changed, see Source\Apps\ApplicationBuilder.
REM   Build.bat clean    Compiles everything again.
SETLOCAL

SET CLEAN=
IF /I "%~1"=="clean" SET CLEAN=clean
CALL "%~dp0Source\Common\BuildRepositories.bat" %CLEAN% "%~dp0." || EXIT /B 1
CALL "%~dp0Images\Build.bat"
EXIT /B %ERRORLEVEL%
