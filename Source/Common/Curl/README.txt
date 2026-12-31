curl 8.24.0 for TightOS: libcurl, and the application curl (Apps\curl).
License: that of curl, see Original\COPYING.

From https://github.com/curl/curl, the release 8.24.0. Original is the .c and .h files of its directories lib, src and include\curl, without curlinfo.c, which is another
program. The changes: src\tool_cfgable.c, so that no bold codes are written to the console; lib\urlapi.c and lib\file.c, so that file:///C:/...
is a file of the drive C:, as on Windows.
Config\curl_config.h is what its build would make, written by hand. It uses OpenSSL, nghttp2, Brotli, zlib and libpsl. Only IPv4.

For another version: replace Original, and make the lists of sources in Library.txt and Apps\curl\Application.txt again.
