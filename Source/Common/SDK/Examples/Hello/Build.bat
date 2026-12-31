@ECHO OFF
REM Compiles the example in TightOS. SDK.rsp has the libraries, so it comes after the source.
g++ "%~dp0Hello.cpp" @\Apps\VisualDev\Development\SDK.rsp -o "%~dp0Hello.bxe"
