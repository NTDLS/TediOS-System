@ECHO OFF
REM Builds the images (BuildImages.bat), then starts the boot CD in Bochs.
REM With "debug", it is the Debug build instead of Release, see Build.bat.
SETLOCAL
CD /D "%~dp0"
SET PATH=%PATH%;C:\Program Files\Bochs-3.1
WHERE bochs.exe >NUL 2>NUL
IF ERRORLEVEL 1 (
	Echo Bochs is missing: install Bochs 3.1, or put bochs.exe in the PATH.
	GOTO Failed
)

SET CD_IMAGE=../../Images/TightOS.iso
FOR %%W IN (release %*) DO IF /I "%%~W"=="debug" SET CD_IMAGE=../../Images/Debug/TightOS.iso
CALL "%~dp0BuildImages.bat" %* || GOTO Failed

REM Empty disks, not formatted. The cylinders, heads and sectors must be the same as in Bochs.bxrc.
CD Emulators\BOCHS
SET IMAGEBUILDER=%~dp0Tools\Bin\ImageBuilder.exe
IF NOT EXIST ata0_Disk0.img "%IMAGEBUILDER%" bochs ata0_Disk0.img 65 16 63 || GOTO Failed
IF NOT EXIST ata1_Disk1.img "%IMAGEBUILDER%" bochs ata1_Disk1.img 4161 16 63 || GOTO Failed

Echo Starting Bochs...
bochs.exe -q -f Bochs.bxrc "ata1-slave: type=cdrom, path=%CD_IMAGE%, status=inserted"
EXIT /B 0

:Failed
Echo.
Echo *** Bochs was not started, see the error above. ***
Pause
EXIT /B 1
