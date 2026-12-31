@ECHO OFF
REM Builds everything, then starts the boot CD in the VirtualBox virtual machine "TightOS" and displays its log.
REM With "debug", it is the Debug build instead of Release, see Build.bat.
SETLOCAL

SET OPTION=
FOR %%W IN (release %*) DO IF /I "%%~W"=="debug" SET OPTION=--debug
CALL "%~dp0BuildEverything.bat" %* || GOTO Failed

Echo Starting VirtualBox...
CALL "%~dp0Emulators\VirtualBox\Run.bat" %OPTION% || GOTO Failed
EXIT /B 0

:Failed
Echo.
Echo *** Something went wrong, see the error above. ***
Pause
EXIT /B 1
