zlib 1.4, from https://zlib.net/zlib-1.4.tar.gz
SHA-256 02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584

Only the files that TightOS needs to compress and decompress, unchanged. See LICENSE. Applications use it through Common\Zip, see
Zip\Zip.h. The options that it is compiled with are in Common\Toolchain.bat.

To update it, replace these files with the new ones.

crc32.c and crc32.h are those of zlib 1.3.1, as NASM has them without its one change. They are for gzip, which curl and others need.
