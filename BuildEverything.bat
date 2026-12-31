@ECHO OFF
REM Builds TightOS together with the repositories next to it, like TightOS-Games, and makes the images with all of it, see
REM Source\Common\FindRepositories.bat. Without any, this is the same as Build.bat. Those with a directory Setup are left out.
REM   BuildEverything.bat [debug] [clean]
REM With "debug", it is the Debug build instead of Release, see Build.bat.
SETLOCAL

SET CONFIGURATION=
FOR %%W IN (release %*) DO IF /I "%%~W"=="debug" SET CONFIGURATION=debug
CALL "%~dp0Source\Common\FindRepositories.bat"
IF DEFINED OTHERS ECHO Building TightOS with%NAMES%...
CALL "%~dp0Source\Common\BuildRepositories.bat" %* "%~dp0." %OTHERS% || EXIT /B 1
CALL "%~dp0Images\Build.bat" %CONFIGURATION% %OTHERS%
EXIT /B %ERRORLEVEL%
