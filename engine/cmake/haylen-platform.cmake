if(APPLE)
  enable_language(OBJC OBJCXX)
endif()

# Mac Catalyst builds through `haylen-catalyst.toolchain.cmake` compile for the `macabi` flavor of iOS, so the engine treats them as iOS.
if(CMAKE_CXX_COMPILER_TARGET MATCHES "-macabi$")
  set(HAYLEN_CATALYST ON)
else()
  set(HAYLEN_CATALYST OFF)
endif()

# Apps of visionOS run the iPhone and iPad API of UIKit, so the engine treats them as iOS too, and scripts see them as iOS apps.
if(CMAKE_SYSTEM_NAME STREQUAL "visionOS")
  set(HAYLEN_VISIONOS ON)
else()
  set(HAYLEN_VISIONOS OFF)
endif()

# A port names its own platform, whatever the system of its toolchain is.
if(HAYLEN_PORT_PLATFORM)
  set(HAYLEN_PLATFORM "${HAYLEN_PORT_PLATFORM}")
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS" OR HAYLEN_CATALYST OR HAYLEN_VISIONOS)
  set(HAYLEN_PLATFORM "ios")
elseif(CMAKE_SYSTEM_NAME STREQUAL "tvOS")
  set(HAYLEN_PLATFORM "tvos")
elseif(ANDROID)
  set(HAYLEN_PLATFORM "android")
elseif(EMSCRIPTEN)
  set(HAYLEN_PLATFORM "web")
elseif(WIN32)
  set(HAYLEN_PLATFORM "windows")
elseif(APPLE)
  set(HAYLEN_PLATFORM "macos")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(HAYLEN_PLATFORM "linux")
else()
  message(FATAL_ERROR "The platform \"${CMAKE_SYSTEM_NAME}\" is not supported.")
endif()

if(HAYLEN_PLATFORM MATCHES "^(macos|windows|linux)$")
  set(HAYLEN_DESKTOP ON)
else()
  set(HAYLEN_DESKTOP OFF)
endif()

# The web, Android, iOS and tvOS build the GPU tests alone, which run in a page of a browser, on a device or an emulator, and on the simulators and Mac Catalyst.
if(HAYLEN_PLATFORM MATCHES "^(web|android|ios|tvos)$")
  set(HAYLEN_GPU_TESTS_ALONE ON)
else()
  set(HAYLEN_GPU_TESTS_ALONE OFF)
endif()

# The interfaces of the system that the engine compiles its system code against, which a port declares in `SYSTEM_API`: POSIX on Apple platforms, Linux and Android, Windows, and the browser, which has the files and the local time of POSIX and no native crashes or native libraries.
if(HAYLEN_PORT_PLATFORM)
  set(HAYLEN_SYSTEM_API "${HAYLEN_PORT_SYSTEM_API}")
elseif(EMSCRIPTEN)
  set(HAYLEN_SYSTEM_API "web")
elseif(WIN32)
  set(HAYLEN_SYSTEM_API "windows")
else()
  set(HAYLEN_SYSTEM_API "posix")
endif()

# On request, the web SDK holds a second player in a slice of its own, the dynamic runtime, which the precompiled runtime of a web editor runs and which loads the side modules of the engine parts of plugins through the dynamic linking of Emscripten. Its tree compiles every object of the engine and its dependencies as position-independent code, which a main module needs, while the runtimes of built apps link their plugins in and keep the static link.
option(HAYLEN_WEB_DYNAMIC_RUNTIME "Build the dynamic runtime of the web SDK, which loads the side modules of plugins" OFF)
if(HAYLEN_WEB_DYNAMIC_RUNTIME AND NOT EMSCRIPTEN)
  message(FATAL_ERROR "The dynamic runtime is a runtime of the web, so only a tree of Emscripten builds it.")
endif()

# The engine port of the web writes the list of the symbols that the libraries of the tree take from the C and C++ libraries once they built, before it links the player, which exports each one that its link defines to the side modules.
set(HAYLEN_WEB_DYNAMIC_EXPORTS "${CMAKE_BINARY_DIR}/haylen-dynamic-exports.txt")

# What the platform allows apps to do, which a port declares in `CAPABILITIES`: Mac Catalyst starts no process of its own, iPhones, iPads, TVs and Apple Vision Pro neither start processes nor write code into memory, and a page does none of the three, except the dynamic runtime of the web, which loads the side modules of plugins.
if(HAYLEN_PORT_PLATFORM)
  set(HAYLEN_CAPABILITIES ${HAYLEN_PORT_CAPABILITIES})
elseif(HAYLEN_PLATFORM STREQUAL "web" AND HAYLEN_WEB_DYNAMIC_RUNTIME)
  set(HAYLEN_CAPABILITIES dynamicLibraries)
elseif(HAYLEN_PLATFORM STREQUAL "web")
  set(HAYLEN_CAPABILITIES "")
elseif(HAYLEN_CATALYST)
  set(HAYLEN_CAPABILITIES dynamicLibraries processes)
elseif(HAYLEN_PLATFORM MATCHES "^(ios|tvos)$")
  set(HAYLEN_CAPABILITIES dynamicLibraries)
else()
  set(HAYLEN_CAPABILITIES dynamicLibraries executableMemory processes)
endif()

# Whether the platform runs threads besides the one that plays the frames, which a page does not and a port declares in `THREADS`.
if(HAYLEN_PORT_PLATFORM)
  set(HAYLEN_THREADS ${HAYLEN_PORT_THREADS})
elseif(HAYLEN_PLATFORM STREQUAL "web")
  set(HAYLEN_THREADS OFF)
else()
  set(HAYLEN_THREADS ON)
endif()

# The function `haylen_add_app` runs in the folders of the apps, which do not see the variables of the engine folder.
set(HAYLEN_PLATFORM "${HAYLEN_PLATFORM}" CACHE INTERNAL "Platform the engine is built for.")
set(HAYLEN_DESKTOP "${HAYLEN_DESKTOP}" CACHE INTERNAL "Whether the platform is a desktop.")

# Windows, Linux and Android reach the XR runtimes of their headsets through OpenXR, whose loader the engine links, while Apple platforms have their own frameworks of XR, the web has WebXR and a port brings the runtime of its platform.
if(HAYLEN_PLATFORM MATCHES "^(windows|linux|android)$")
  set(HAYLEN_OPENXR ON)
else()
  set(HAYLEN_OPENXR OFF)
endif()
set(HAYLEN_OPENXR "${HAYLEN_OPENXR}" CACHE INTERNAL "Whether the engine reaches the XR runtime of the system through OpenXR.")

# Lua is compiled as C++ by Varn, so a Lua error unwinds as a C++ exception and a yield jumps back to its resume with `_longjmp`, and the browser build uses the native exceptions and the native `longjmp` of WebAssembly that Varn builds with. Every target of the browser build compiles with the SIMD instructions of WebAssembly too, which every browser that the web build supports runs, since the inline functions of the standard library take vector types of their own with them, and two objects compiled with and without them give one function two signatures.
if(EMSCRIPTEN)
  add_compile_options(-fwasm-exceptions -sSUPPORT_LONGJMP=wasm -msimd128)
  add_link_options(-fwasm-exceptions -sSUPPORT_LONGJMP=wasm)
endif()
if(HAYLEN_WEB_DYNAMIC_RUNTIME)
  add_compile_options(-fPIC)
endif()

# Every x64 target compiles with the SSE4.2 and POPCNT instructions of x86-64-v2, which libraries that pick their SIMD instructions when they compile use, such as Jolt Physics, so every object of a program holds the same code of the inline functions they share. The entry points of Windows and Linux check them before anything else runs, every Mac and the translation of Apple silicon run them and the x64 ABI of Android requires them. MSVC compiles the intrinsics of those instructions without a flag of its own.
set(HAYLEN_X64_INSTRUCTIONS "")
if(NOT EMSCRIPTEN AND NOT MSVC AND (CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64" OR (NOT CMAKE_OSX_ARCHITECTURES AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")))
  set(HAYLEN_X64_INSTRUCTIONS -msse4.2 -mpopcnt)
endif()
add_compile_options(${HAYLEN_X64_INSTRUCTIONS})

# Every target compiles without fusing a multiplication and an addition into one operation, which Clang and GCC do by default where the processor has the instruction, such as on Apple silicon and the arm64 of Android, while x86-64-v2 and WebAssembly have none, so the physics of Jolt, which builds cross-platform deterministic, and the engine code that feeds its steps round the same way on every platform. MSVC fuses nothing under its default `/fp:precise`.
set(HAYLEN_FLOAT_OPTIONS "")
if(NOT MSVC)
  set(HAYLEN_FLOAT_OPTIONS -ffp-contract=off)
endif()
add_compile_options(${HAYLEN_FLOAT_OPTIONS})

message(STATUS "Haylen platform: \"${HAYLEN_PLATFORM}\"")
