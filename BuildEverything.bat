@ECHO OFF
REM Builds all of TightOS: the images, see BuildImages.bat, and then the setups of the repositories next to it that are not on them, see
REM BuildSetups.bat. That takes far longer than the images alone, most of all the first time.
REM   BuildEverything.bat [debug] [clean]
REM With "debug", it is the Debug build instead of Release, see Build.bat. That only makes the images: setups are only made of the Release build.
SETLOCAL

SET CONFIGURATION=
FOR %%W IN (release %*) DO IF /I "%%~W"=="debug" SET CONFIGURATION=debug
CALL "%~dp0BuildImages.bat" %* || EXIT /B 1
IF DEFINED CONFIGURATION (
	ECHO Setups are only made of the Release build.
	EXIT /B 0
)
CALL "%~dp0Source\Common\BuildSetupRepositories.bat" %*
EXIT /B %ERRORLEVEL%
