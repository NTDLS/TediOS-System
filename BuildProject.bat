@ECHO OFF
REM Builds a project or a solution of Visual Dev on Windows, like vdbuild does in TightOS. For applications that are built like those of TightOS.
REM   BuildProject.bat <file.vdproj | file.vdsln> [options]
REM     debug                   The Debug build. Without it, it is Release, which goes to the FileSystem of the repository, and so to the images. Debug goes
REM                             to Obj\Debug\FileSystem, for the images of Debug.
REM     /configuration <name>   The same with a name, also for other configurations that the project has.
REM     /rebuild                Compiles everything of these projects again.
REM     /optimize <how>         none, speed or size, instead of what the project says. The next build without it compiles everything again.
REM     /debug on               With information for the debugger.
REM     /define <NAME=value>    More than one is possible.
REM     /option <option>        For the compiler, like -Wextra. More than one is possible.
REM Example: BuildProject.bat Source\Apps\Apps.vdsln debug
IF "%~1"=="" (
	ECHO Usage: BuildProject.bat ^<file.vdproj ^| file.vdsln^> [debug] [/configuration ^<name^>] [/rebuild] [/optimize ^<none ^| speed ^| size^>] [/debug on]
	EXIT /B 1
)
IF NOT EXIST "%~1" (
	ECHO There is no %~1
	EXIT /B 1
)
SET PROJECT=%~f1
REM All that comes after the file, as it was typed: SHIFT would make two of "FOO=1".
SET OPTIONS=%*
CALL SET OPTIONS=%%OPTIONS:*%1=%%
CALL "%~dp0Source\Common\BuildApplication.bat" "%PROJECT%" %OPTIONS%
EXIT /B %ERRORLEVEL%
