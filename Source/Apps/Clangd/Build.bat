@ECHO OFF
REM Takes long the first time, so the Build.bat of everything leaves it out: see on-demand in Source\Common\Llvm\Library.txt.
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" Clangd LibStdCxx Llvm Newlib
