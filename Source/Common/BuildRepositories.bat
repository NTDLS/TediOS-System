@ECHO OFF
REM Builds everything in one or more repositories: each directory in their Source\Apps and Source\TestApps that has a Build.bat, the
REM kernel in Source\Kernel, and the libraries.
REM   BuildRepositories.bat [debug | release] [clean] <directories of the repositories>
REM What is built goes to the FileSystem of each, or with "debug" to Obj\Debug\FileSystem. With "clean", everything in them is compiled again.
SETLOCAL
CALL "%~dp0Toolchain.bat"
SET SYSTEM=%~dp0..\..
SET APPLICATIONBUILDER=%SYSTEM%\Tools\Bin\ApplicationBuilder.exe
IF NOT EXIST "%APPLICATIONBUILDER%" CALL "%SYSTEM%\BuildTools.bat" builders || EXIT /B 1
SET TEDIOS_SYSTEM=%SYSTEM%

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
SET BUILD_LIST=%TEMP%\TediOS-%RANDOM%.txt
IF EXIST "%BUILD_LIST%" Del "%BUILD_LIST%"
:NextRepository
IF "%~1"=="" GOTO HaveList
IF NOT EXIST "%~1\Source" (
	ECHO There is no %~1\Source. Possible are debug, release and clean, and directories of repositories.
	EXIT /B 1
)
IF EXIST "%~1\Source\Kernel\Build.bat" CALL "%~1\Source\Kernel\Build.bat" || EXIT /B 1
FOR /D %%A IN ("%~1\Source\Apps\*" "%~1\Source\TestApps\*") DO (
	IF EXIST "%%A\Build.bat" CALL "%%A\Build.bat" || EXIT /B 1
)
SHIFT
GOTO NextRepository

:HaveList
"%APPLICATIONBUILDER%" "%SYSTEM%" "%BUILD_LIST%" --all %DEBUG% %CLEAN%
EXIT /B %ERRORLEVEL%
