# Builds Linux programs against the sysroot that `haylen-linux-sysroot.json` pins, the headers and the libraries of a distribution with an old C library, so they start on that distribution and on every newer one, whatever the machine that builds them.
# The tooling copies this file into the folder of the sysroot it unpacked, whose path names the pins, so a tree of other pins configures again from nothing.

set(CMAKE_SYSROOT "${CMAKE_CURRENT_LIST_DIR}")
# The distribution keeps its libraries in a folder that CMake searches only on machines that keep theirs there too.
set(CMAKE_SYSTEM_LIBRARY_PATH /usr/lib64)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(ENV{PKG_CONFIG_SYSROOT_DIR} "${CMAKE_SYSROOT}")
set(ENV{PKG_CONFIG_LIBDIR} "${CMAKE_SYSROOT}/usr/lib64/pkgconfig:${CMAKE_SYSROOT}/usr/share/pkgconfig")
# The build of OpenSSL takes no sysroot from CMake and reads the options of its compiles from this variable, which it records and which names its prebuilt package.
set(ENV{CPPFLAGS} "--sysroot=${CMAKE_SYSROOT}")
