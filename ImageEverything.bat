@ECHO OFF
REM Makes the images with TightOS and the repositories next to it, like TightOS-Games, from what has been built already. Nothing is compiled, so
REM build what you changed first, with its own Build.bat. See Source\Common\FindRepositories.bat.
REM   ImageEverything.bat [debug]
REM With "debug", it is the images of the Debug build instead of Release, see Build.bat.
SETLOCAL

SET CONFIGURATION=
IF /I "%~1"=="debug" SET CONFIGURATION=debug
CALL "%~dp0Source\Common\FindRepositories.bat"
IF DEFINED OTHERS ECHO Making the images with%NAMES%...
CALL "%~dp0Images\Build.bat" %CONFIGURATION% %OTHERS%
EXIT /B %ERRORLEVEL%
