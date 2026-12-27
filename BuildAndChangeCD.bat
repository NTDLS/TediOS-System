@ECHO OFF
REM Builds everything, then gives the running Hyper-V virtual machine "TediOS" the new boot CD, as drive D:. The new applications
REM can then be used without starting again, like "d:\apps\utility\sha1", or copied to the disk with "install".
REM With "debug", it is the Debug build instead of Release, see Build.bat.
SETLOCAL

SET OPTION=
FOR %%W IN (release %*) DO IF /I "%%~W"=="debug" SET OPTION=--debug
CALL "%~dp0BuildEverything.bat" %* || GOTO Failed

CALL "%~dp0Emulators\HyperV\Run.bat" --change-cd %OPTION% || GOTO Failed
EXIT /B 0

:Failed
Echo.
Echo *** Something went wrong, see the error above. ***
Pause
EXIT /B 1
