# Settings that every target of the engine and its dependencies compiles with, so release binaries hold nothing of the machine that built them and their linkers drop the code nothing calls.

# Binaries and their debug information name the files of the engine, of its build tree, of its dependencies and of the prebuilt packages of Varn by `engine`, `build`, `deps` and `packages`, never by the folders of the machine that built them, so the objects of a source are the same in every folder, compiler caches share them between trees and machines, and crash reports, assertions and sanitizer reports name the files of the repository. The debug information names the build tree, the folder that each compile runs in, as `.`, so a debugger that starts at the root of the repository finds the sources of the engine as they are named, as `docs/tools/build.md` describes. A later map wins over an earlier one that matches the same path, so the files of the build tree and of the dependencies take their own names. MSVC has no such option, so a Windows build keeps the full paths of its sources.
if(NOT MSVC)
  set(haylen_cpm_cache "${CPM_SOURCE_CACHE}")
  if(NOT haylen_cpm_cache)
    set(haylen_cpm_cache "$ENV{CPM_SOURCE_CACHE}")
  endif()
  add_compile_options("-fdebug-prefix-map=${CMAKE_BINARY_DIR}=." "-ffile-prefix-map=${HAYLEN_ENGINE_DIR}/=engine/" "-ffile-prefix-map=${CMAKE_BINARY_DIR}/=build/")
  if(haylen_cpm_cache)
    file(REAL_PATH "${haylen_cpm_cache}" haylen_cpm_cache)
    add_compile_options("-ffile-prefix-map=${haylen_cpm_cache}/=deps/")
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

# A Release build compiles the engine and its dependencies to the intermediate code of the compiler, so the link of each program optimizes the engine, its dependencies and the program as one and drops what the program never reaches. The prebuilt SDK keeps that code, so an app that links it is optimized the same way. The tools of Apple build an xcframework only from machine code, and the intermediate code of MSVC makes the one library of the SDK larger than the 4 GB that a library of Windows holds, so those compile without it, while a C++ app that compiles the engine with MSVC keeps it.
include(CheckIPOSupported)
check_ipo_supported(RESULT HAYLEN_LINK_TIME_OPTIMIZATION LANGUAGES C CXX)
if(HAYLEN_BUILD_FRAMEWORK OR (MSVC AND HAYLEN_BUILD_SDK))
  set(HAYLEN_LINK_TIME_OPTIMIZATION OFF)
endif()
if(HAYLEN_LINK_TIME_OPTIMIZATION)
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
endif()

# Every function and object lands in a section of its own, so linking with "--gc-sections" drops what a release never calls. Apple linkers strip dead code by atom without them.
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
