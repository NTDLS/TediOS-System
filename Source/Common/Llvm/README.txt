LLVM 23.1.8 for TediOS: only what clangd uses of it, with clang and clang-tidy. This is for Source/Common/Llvm and Source/Apps/Clangd.
Source/Apps/Clangd/Build.bat compiles it, and Build.bat in the root does not: see on-demand in Library.txt. Nothing here is needed for that, only for
another version of LLVM.
License: Apache 2.0 with the LLVM exceptions, see LICENSE.TXT in the directories of Original.

From https://github.com/llvm/llvm-project/releases, llvm-project-23.1.8.src.tar.xz.

What is where:
  Original            The files of LLVM that clangd uses, with the changes of TediOS.patch.
  Generated           What CMake and the tblgen tools of LLVM have made: the settings, and tables from the .td files. Those are not here, nothing reads them.
  Include             The headers that clang has itself. They go to TediOS, where clangd finds them from its own directory.
  Config              For CMake, only for another version.
  Library.txt         The files and options, from CMake.

TediOS.patch has all changes in Original: "patch -p1 < TediOS.patch" in the directory of LLVM.
  Support/Path.h, Unix/Path.inc     Paths are like those of Windows, C:\Apps, and the functions for files are those of Unix. The directory for temporary
                                    files and the path of the application come from TediOS.
  Support/Unix/Program.inc          Starts processes with spawnv() of Newlib: there is no fork().
  Support/Unix/Signals.inc, Unix.h  Without dlfcn.h.
  Support/raw_socket_stream.cpp     Not there: there are no sockets with a path.
  clangd/support/Path               Capitals do not matter in the names of files.
  clang/lib/Lex, clang/lib/Frontend Drive letters.
  clang/lib/AST/ASTContext.cpp      A comment behind a function, in the same line, is its comment, as in the headers of TediOS.
  Two CMakeLists.txt                The compiler on the PC is a 32-bit application. It has too little memory for these files without the options.
                                    Library.txt has the same files.

To update:
1. The tools, for the PC, in a prompt of Visual Studio with CMake and Ninja:
     cmake -G Ninja -S llvm -B host -DCMAKE_BUILD_TYPE=Release <options>
     ninja -C host llvm-min-tblgen llvm-tblgen clang-tblgen clang-tidy-confusable-chars-gen
2. clangd for TediOS, after Build.bat of TediOS. GCC_HOME is the directory of the compiler, and EMPTY_LIBRARIES that of empty archives with the names
   in Config/tedios.cmake.
     cmake -G Ninja -S llvm -B tedios -DCMAKE_TOOLCHAIN_FILE=<TediOS>/Source/Common/Llvm/Config/tedios.cmake -DCMAKE_BUILD_TYPE=Release <options>
       -DLLVM_HOST_TRIPLE=x86_64-unknown-elf -DLLVM_DEFAULT_TARGET_TRIPLE=x86_64-unknown-elf -DLLVM_NATIVE_TOOL_DIR=<host>/bin
       -DLLVM_TABLEGEN=<host>/bin/llvm-tblgen.exe -DCLANG_TABLEGEN=<host>/bin/clang-tblgen.exe -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF
       -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_LIBEDIT=OFF -DLLVM_ENABLE_LIBCURL=OFF -DLLVM_ENABLE_HTTPLIB=OFF -DLLVM_ENABLE_PLUGINS=OFF
       -DCLANG_PLUGIN_SUPPORT=OFF -DLLVM_ENABLE_PIC=OFF -DLLVM_ENABLE_THREADS=ON -DCLANGD_BUILD_XPC=OFF -DCLANGD_ENABLE_REMOTE=OFF
       -DLLVM_ENABLE_WARNINGS=OFF
     ninja -C tedios clangd
   <options> are: -DLLVM_ENABLE_PROJECTS=clang;clang-tools-extra -DLLVM_TARGETS_TO_BUILD=X86 -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF
   -DLLVM_INCLUDE_EXAMPLES=OFF -DLLVM_INCLUDE_DOCS=OFF -DCLANG_ENABLE_STATIC_ANALYZER=OFF
3. "ninja -C tedios -t deps" says which files were read. Copy those to Original and Generated, without the .td files: tools/clang of the build is
   Generated/clang, tools/clang/tools/extra is Generated/clang-tools-extra, and the rest is Generated/llvm. "ninja -C tedios -t commands clangd" has the
   directories and options for Library.txt.
4. Include is lib/clang/<version>/include of the build, without the headers for other processors than x86. The version is also in Library.txt.
