# Settings that every target of the engine and its dependencies compiles with, so release binaries hold nothing of the machine that built them and their linkers drop the code nothing calls.

include(haylen-prefix-maps)

# Binaries and their debug information name the files of the engine, of its build tree, of its dependencies, of the prebuilt packages of Varn and of the toolchain by `engine`, `build`, `deps`, `packages` and the names of `haylen-prefix-maps.cmake`, and the other files of the project that adds the engine by their paths inside it, never by the folders of the machine that built them, so the objects of a source are the same in every folder, compiler caches share them between trees and machines, and crash reports, assertions and sanitizer reports name the files of the repository. The debug information names the build tree, the folder that each compile runs in, as `.`, so a debugger that starts at the root of the repository finds the sources of the engine as they are named, as `docs/tools/build.md` describes. A later map wins over an earlier one that matches the same path, so the files of the build tree and of the dependencies take their own names. MSVC has no such option, so a Windows build keeps the full paths of its sources.
if(NOT MSVC)
  set(haylen_cpm_cache "${CPM_SOURCE_CACHE}")
  if(NOT haylen_cpm_cache)
    set(haylen_cpm_cache "$ENV{CPM_SOURCE_CACHE}")
  endif()
  # A project that adds the engine may compile files of its own in the scope of the engine, which take their paths inside the project.
  if(NOT CMAKE_SOURCE_DIR STREQUAL HAYLEN_ENGINE_DIR)
    add_compile_options("-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=")
  endif()
  haylen_toolchain_prefix_maps(haylen_toolchain_maps)
  add_compile_options(${haylen_toolchain_maps} "-fdebug-prefix-map=${CMAKE_BINARY_DIR}=." "-ffile-prefix-map=${HAYLEN_ENGINE_DIR}/=engine/" "-ffile-prefix-map=${CMAKE_BINARY_DIR}/=build/")
  # CPM names the sources of the dependencies through the folder of its cache as it is given, and paths that a tool resolves name them through the target of that folder where it is a symbolic link, so both take `deps/`.
  if(haylen_cpm_cache)
    file(REAL_PATH "${haylen_cpm_cache}" haylen_cpm_target)
    add_compile_options("-ffile-prefix-map=${haylen_cpm_cache}/=deps/")
    if(NOT haylen_cpm_target STREQUAL haylen_cpm_cache)
      add_compile_options("-ffile-prefix-map=${haylen_cpm_target}/=deps/")
    endif()
  endif()
  # The prebuilt packages of the dependencies that Varn builds with their own build systems, such as the headers of OpenSSL, lie in the folder that `VARN_PACKAGE_CACHE` names, as Varn takes it, which their files name as `packages/`.
  set(haylen_package_cache "${VARN_PACKAGE_CACHE}")
  if(NOT haylen_package_cache)
    file(TO_CMAKE_PATH "$ENV{VARN_PACKAGE_CACHE}" haylen_package_cache)
  endif()
  if(haylen_package_cache)
    add_compile_options("-ffile-prefix-map=${haylen_package_cache}/=packages/")
  endif()
endif()

# Linux links with lld, which links a large program in a fraction of the memory and the time of GNU ld and reads the intermediate code of Clang, so every link of a Linux build and of the programs that link the engine runs through it, and no other linker serves Linux.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  include(CheckLinkerFlag)
  check_linker_flag(CXX "-fuse-ld=lld" HAYLEN_LINKS_WITH_LLD)
  if(NOT HAYLEN_LINKS_WITH_LLD)
    message(FATAL_ERROR "Linux builds link with lld, and the compiler \"${CMAKE_CXX_COMPILER}\" finds no \"ld.lld\". Install lld, such as with \"sudo apt install lld\", and configure the build again.")
  endif()
  add_link_options(-fuse-ld=lld)
endif()

# A Release build compiles the engine and its dependencies to the intermediate code of the compiler, so the link of each program optimizes the engine, its dependencies and the program as one and drops what the program never reaches. The prebuilt SDK keeps that code, so an app that links it is optimized the same way. The tools of Apple build an xcframework only from machine code, and the intermediate code of MSVC makes the one library of the SDK larger than the 4 GB that a library of Windows holds, so those compile without it, while a C++ app that compiles the engine with MSVC keeps it. On Linux, lld reads the intermediate code of Clang, which Clang archives with its own `llvm-ar`, and not the one of GCC, so a Linux build with GCC, which checks the warnings of GCC, compiles to machine code. The probe of `check_ipo_supported` links with the default linker of the compiler and not with lld, so it does not decide for Linux.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    if(NOT CMAKE_C_COMPILER_AR OR NOT CMAKE_CXX_COMPILER_AR OR NOT CMAKE_CXX_COMPILER_RANLIB)
      message(FATAL_ERROR "Linux builds with Clang archive the intermediate code of Release builds with \"llvm-ar\" and \"llvm-ranlib\", which CMake finds next to \"${CMAKE_CXX_COMPILER}\" or on the path. Install LLVM, such as with \"sudo apt install llvm\", and configure the build again.")
    endif()
    set(HAYLEN_LINK_TIME_OPTIMIZATION ON)
  else()
    set(HAYLEN_LINK_TIME_OPTIMIZATION OFF)
  endif()
else()
  include(CheckIPOSupported)
  check_ipo_supported(RESULT HAYLEN_LINK_TIME_OPTIMIZATION LANGUAGES C CXX)
endif()
if(HAYLEN_BUILD_FRAMEWORK OR (MSVC AND HAYLEN_BUILD_SDK))
  set(HAYLEN_LINK_TIME_OPTIMIZATION OFF)
endif()
if(HAYLEN_LINK_TIME_OPTIMIZATION)
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
endif()

# Every function and object lands in a section of its own, so linking with `--gc-sections` drops what a release never calls. Apple linkers strip dead code by atom without them.
if(NOT MSVC AND NOT APPLE)
  add_compile_options(-ffunction-sections -fdata-sections)
endif()

# Apple executables export every global symbol unless told otherwise, so the engine and the dependencies that CMake builds keep theirs hidden there. Other platforms export nothing from an executable by default, and the library of an Android app names its exports in a version script.
if(APPLE)
  set(CMAKE_C_VISIBILITY_PRESET hidden)
  set(CMAKE_CXX_VISIBILITY_PRESET hidden)
  set(CMAKE_OBJC_VISIBILITY_PRESET hidden)
  set(CMAKE_OBJCXX_VISIBILITY_PRESET hidden)
  set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
endif()
