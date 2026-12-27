@ECHO OFF
REM Builds everything in one or more repositories: each directory in their Source\Apps and Source\TestApps that has a Build.bat, the
REM kernel in Source\Kernel, and the libraries.
REM   BuildRepositories.bat [clean] <directories of the repositories>
REM What is built goes to the FileSystem of each. With "clean", everything in them is compiled again.
SETLOCAL
CALL "%~dp0Toolchain.bat"
SET SYSTEM=%~dp0..\..
SET APPLICATIONBUILDER=%SYSTEM%\Tools\Bin\ApplicationBuilder.exe
IF NOT EXIST "%APPLICATIONBUILDER%" CALL "%SYSTEM%\BuildTools.bat" builders || EXIT /B 1
SET TEDIOS_SYSTEM=%SYSTEM%

SET CLEAN=
IF /I NOT "%~1"=="clean" GOTO Start
SET CLEAN=--clean
SHIFT

REM With BUILD_LIST, each Build.bat only adds its application to that file. They are then built together.
:Start
SET BUILD_LIST=%TEMP%\TediOS-%RANDOM%.txt
IF EXIST "%BUILD_LIST%" Del "%BUILD_LIST%"
:NextRepository
IF "%~1"=="" GOTO HaveList
IF EXIST "%~1\Source\Kernel\Build.bat" CALL "%~1\Source\Kernel\Build.bat" || EXIT /B 1
FOR /D %%A IN ("%~1\Source\Apps\*" "%~1\Source\TestApps\*") DO (
	IF EXIST "%%A\Build.bat" CALL "%%A\Build.bat" || EXIT /B 1
)
SHIFT
GOTO NextRepository

:HaveList
"%APPLICATIONBUILDER%" "%SYSTEM%" "%BUILD_LIST%" --all %CLEAN%
EXIT /B %ERRORLEVEL%
