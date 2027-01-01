@ECHO OFF
REM Has TightOS-Build make the tools that every build needs: ApplicationBuilder, ImageBuilder and package. BuildRepositories.bat and
REM BuildApplication.bat call it when one is missing. TightOS-Build is where TIGHTOS_BUILD says, or else in the directory next to TightOS.
IF NOT DEFINED TIGHTOS_BUILD SET TIGHTOS_BUILD=%~dp0..\..\..\TightOS-Build
IF NOT EXIST "%TIGHTOS_BUILD%\BuildTools.bat" (
	ECHO TightOS-Build is not in %TIGHTOS_BUILD%. Put it next to TightOS-System, or set TIGHTOS_BUILD to its directory.
	EXIT /B 1
)
CALL "%TIGHTOS_BUILD%\BuildTools.bat" builders
EXIT /B %ERRORLEVEL%
