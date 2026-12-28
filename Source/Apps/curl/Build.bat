@ECHO OFF
CALL "%~dp0..\..\Common\BuildApplication.bat" "%~dp0" curl Curl OpenSSL Nghttp2 Brotli Psl Zlib Newlib %*
