@ECHO OFF
REM Sets OTHERS to the directories of the repositories next to TightOS that have applications, and NAMES to their names. Their names start with
REM "TightOS-", and they have a Build.bat and a Source\Common\BuildApplication.bat. BuildEverything.bat and ImageEverything.bat use it, so it
REM has no SETLOCAL: the two variables stay set for them.
REM One with a directory Setup is left out: it is installed with a setup, and is not part of the images, see BuildRepositories.bat.
SET OTHERS=
SET NAMES=
FOR /D %%R IN ("%~dp0..\..\..\TightOS-*") DO CALL :AddRepository "%%~fR"
EXIT /B 0

REM Only TightOS has a kernel: this one, or another copy.
:AddRepository
IF EXIST "%~1\Source\Kernel" EXIT /B 0
IF EXIST "%~1\Setup" EXIT /B 0
IF NOT EXIST "%~1\Source\Common\BuildApplication.bat" EXIT /B 0
IF NOT EXIST "%~1\Build.bat" EXIT /B 0
SET OTHERS=%OTHERS% "%~1"
SET NAMES=%NAMES% %~nx1
EXIT /B 0
