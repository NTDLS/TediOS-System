OpenSSL 3.5.10 (long-term support) for TightOS: TLS and cryptography. curl and WebKit need it; TightOS itself uses Mbed TLS, see Common\Tls.
License: Apache 2.0, see Original\LICENSE.txt.

From https://github.com/openssl/openssl, the release 3.5.10. Original is its directories include, crypto, ssl and providers, without the files of
its own build, with the changes below. Generated is what its build makes first, the same on every PC, so that no Perl is needed to build TightOS.

To make Generated and the list of sources again, for another version: in MSYS2, in an empty directory,
  perl <source>/Configure linux-x86_64 no-shared no-dso no-engine no-module no-tests no-apps no-docs no-async no-afalgeng no-ktls
       no-secure-memory no-ui-console --with-rand-seed=getrandom --prefix=/TightOS --openssldir=/System/OpenSSL
  make build_generated, and make each generated source that is in the list of libcrypto.a and libssl.a in the Makefile.
The assembly files are renamed from .s to .S.

The changes for TightOS:
  crypto\x509\x509_def.c                            The certificates that are trusted are in \System\TrustedRoots.pem of the disk that TightOS
                                                    started from.
  providers\implementations\rands\seeding\rand_unix.c  Random numbers come from getentropy().
