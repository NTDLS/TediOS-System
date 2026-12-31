libpsl 0.23.3 for TightOS: the public suffix list, so that no site can set a cookie for all of "co.uk".
License: MIT, see Original\COPYING. lookup_string_in_fixed_set.c has that of Chromium, see Original\LICENSE.chromium.

From https://github.com/rockdaboot/libpsl, the release 0.23.3: the files of src and include that are compiled, unchanged. Original\suffixes_dafsa.h is the
list itself, as it was in the release. It is built without ICU, which is large and in the repository of the browser: names with other
letters than those of English have to be given as punycode (xn--...), as they are on the network.
