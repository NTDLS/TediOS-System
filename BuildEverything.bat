@ECHO OFF
REM Builds TediOS together with the repositories next to it, like TediOS-Games, and makes the images with all of it. Their names start with
REM "TediOS-", and they have a Build.bat and a Source\Common\BuildApplication.bat. Without any, this is the same as Build.bat.
REM   BuildEverything.bat [debug] [clean]
REM With "debug", it is the Debug build instead of Release, see Build.bat.
SETLOCAL

SET CONFIGURATION=
FOR %%W IN (release %*) DO IF /I "%%~W"=="debug" SET CONFIGURATION=debug
SET OTHERS=
FOR /D %%R IN ("%~dp0..\TediOS-*") DO CALL :AddRepository "%%~fR"
IF DEFINED OTHERS ECHO Building TediOS with%NAMES%...
CALL "%~dp0Source\Common\BuildRepositories.bat" %* "%~dp0." %OTHERS% || EXIT /B 1
CALL "%~dp0Images\Build.bat" %CONFIGURATION% %OTHERS%
EXIT /B %ERRORLEVEL%

REM Only TediOS has a kernel: this one, or another copy.
:AddRepository
IF EXIST "%~1\Source\Kernel" EXIT /B 0
IF NOT EXIST "%~1\Source\Common\BuildApplication.bat" EXIT /B 0
IF NOT EXIST "%~1\Build.bat" EXIT /B 0
SET OTHERS=%OTHERS% "%~1"
SET NAMES=%NAMES% %~nx1
EXIT /B 0
