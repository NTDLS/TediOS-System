@ECHO OFF
REM Builds TightOS, and then every repository next to it that has a setup script in Setup, which makes its setups: Setup\Output\{Name}-Setup.bxe.
REM Those are not part of the images, see Source\Common\BuildRepositories.bat. There is no list of them: a new one only needs its directory Setup.
REM   BuildSetups.bat [clean]
SETLOCAL
CALL "%~dp0Source\Common\BuildRepositories.bat" %* "%~dp0." || EXIT /B 1
FOR /D %%R IN ("%~dp0..\TightOS-*") DO (
	IF EXIST "%%~fR\Setup\*.setup" (
		ECHO.
		ECHO Building %%~nxR...
		CALL "%%~fR\Build.bat" %* || EXIT /B 1
	)
)
EXIT /B 0
