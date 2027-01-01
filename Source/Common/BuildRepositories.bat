@ECHO OFF
REM Builds everything in one or more repositories: each directory in their Source\Apps and Source\TestApps that has a Build.bat, the
REM kernel in Source\Kernel, and the libraries.
REM   BuildRepositories.bat [debug | release] [clean] <directories of the repositories>
REM What is built goes to the FileSystem of each, or with "debug" to Obj\Debug\FileSystem. With "clean", everything in them is compiled again.
REM
REM The tools that it uses are made by TightOS-Build, which is where TIGHTOS_BUILD says, or else in the directory next to TightOS.
REM
REM A repository with a directory Setup is not part of the images of TightOS, see TightOS-Build. It is installed with a setup:
REM   Setup\{Name}.setup   A setup script. It is compiled to Setup\Output\{Name}-Setup.bxe after a Release build.
REM   Setup\Needs.txt      What is built too, one on each line, from the directory that the repositories are in: another repository, or a
REM                        Build.bat of an application that no build of everything has, like that of clangd.
SETLOCAL
CALL "%~dp0Toolchain.bat"
SET SYSTEM=%~dp0..\..
IF NOT DEFINED TIGHTOS_BUILD SET TIGHTOS_BUILD=%SYSTEM%\..\TightOS-Build
SET APPLICATIONBUILDER=%TIGHTOS_BUILD%\Tools\Bin\ApplicationBuilder.exe
IF NOT EXIST "%APPLICATIONBUILDER%" CALL "%SYSTEM%\Source\Common\BuildTools.bat" || EXIT /B 1
SET TIGHTOS_SYSTEM=%SYSTEM%

SET CLEAN=
SET DEBUG=
:NextWord
IF /I "%~1"=="clean" GOTO Clean
IF /I "%~1"=="debug" GOTO Debug
IF /I "%~1"=="release" GOTO Release
GOTO Start
:Clean
SET CLEAN=--clean
SHIFT
GOTO NextWord
:Debug
SET DEBUG=--debug
SHIFT
GOTO NextWord
:Release
SET DEBUG=
SHIFT
GOTO NextWord

REM With BUILD_LIST, each Build.bat only adds its application to that file. They are then built together.
:Start
SET BUILD_LIST=%TEMP%\TightOS-%RANDOM%.txt
IF EXIST "%BUILD_LIST%" Del "%BUILD_LIST%"
SET SETUPS=
SET ALONE=
:NextRepository
IF "%~1"=="" GOTO HaveList
IF NOT EXIST "%~1\Source" (
	ECHO There is no %~1\Source. Possible are debug, release and clean, and directories of repositories.
	EXIT /B 1
)
CALL :AddApplications "%~f1" || EXIT /B 1
IF EXIST "%~1\Setup\*.setup" SET SETUPS=%SETUPS% "%~f1"
IF EXIST "%~1\Setup\Needs.txt" (
	FOR /F "usebackq delims=" %%N IN ("%~1\Setup\Needs.txt") DO CALL :AddNeeded "%~f1\..\%%N" || EXIT /B 1
)
SHIFT
GOTO NextRepository

:HaveList
"%APPLICATIONBUILDER%" "%SYSTEM%" "%BUILD_LIST%" --all %DEBUG% %CLEAN% || EXIT /B 1

REM What is not part of a build of everything is built on its own.
SET BUILD_LIST=
SET WORDS=
IF DEFINED CLEAN SET WORDS=clean
IF DEFINED DEBUG SET WORDS=debug %WORDS%
FOR %%B IN (%ALONE%) DO CALL "%%~B" %WORDS% || EXIT /B 1

IF NOT DEFINED SETUPS EXIT /B 0
IF DEFINED DEBUG (
	ECHO Setups are only made of the Release build.
	EXIT /B 0
)
SET PACKAGE=%TIGHTOS_BUILD%\Tools\Bin\package.exe
IF NOT EXIST "%PACKAGE%" CALL "%SYSTEM%\Source\Common\BuildTools.bat" || EXIT /B 1
FOR %%R IN (%SETUPS%) DO CALL :MakeSetups "%%~R" || EXIT /B 1
EXIT /B 0

REM ----------------------------------------------------------------------------------------------------------------------
REM Adds the applications of the repository %1 to the list.
:AddApplications
IF EXIST "%~1\Source\Kernel\Build.bat" CALL "%~1\Source\Kernel\Build.bat" || EXIT /B 1
FOR /D %%A IN ("%~1\Source\Apps\*" "%~1\Source\TestApps\*") DO (
	IF EXIST "%%A\Build.bat" CALL "%%A\Build.bat" || EXIT /B 1
)
EXIT /B 0

REM One line of Needs.txt.
:AddNeeded
IF NOT EXIST "%~f1" (
	ECHO %~f1 is needed for a setup, and is not there.
	EXIT /B 1
)
IF /I "%~x1"==".bat" (
	SET ALONE=%ALONE% "%~f1"
	EXIT /B 0
)
CALL :AddApplications "%~f1"
EXIT /B %ERRORLEVEL%

REM Compiles the scripts of the repository %1.
:MakeSetups
IF NOT EXIST "%~1\Setup\Output" MD "%~1\Setup\Output" || EXIT /B 1
FOR %%S IN ("%~1\Setup\*.setup") DO (
	ECHO Making %%~nS-Setup.bxe...
	"%PACKAGE%" "%%~fS" "%~1\Setup\Output\%%~nS-Setup.bxe" || EXIT /B 1
)
EXIT /B 0
