@ECHO OFF
REM Builds every repository next to TightOS that has a setup script in Setup, which makes its setups: Setup\Output\{Name}-Setup.bxe. There is
REM no list of them: a new one only needs its directory Setup. BuildSetups.bat and BuildEverything.bat use it, after they have built TightOS.
REM   BuildSetupRepositories.bat [clean]
FOR /D %%R IN ("%~dp0..\..\..\TightOS-*") DO (
	IF EXIST "%%~fR\Setup\*.setup" (
		ECHO.
		ECHO Building %%~nxR...
		CALL "%%~fR\Build.bat" %* || EXIT /B 1
	)
)
EXIT /B 0
