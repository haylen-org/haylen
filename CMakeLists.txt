cmake_minimum_required(VERSION 3.28...4.4)

project(haylen-workspace LANGUAGES C CXX)

# Samples build against an engine SDK through `haylen app run` and the backend of their target, and the C++ sample is a CMake project of its own, so the workspace builds the engine with its tools, and its tests build the starter C++ app of `templates/cpp`.
set(HAYLEN_BUILD_PLAYER ON CACHE BOOL "Build the \"haylen\" player.")
set(HAYLEN_BUILD_TESTS ON CACHE BOOL "Build the engine tests.")
set(HAYLEN_BUILD_BENCHMARKS ON CACHE BOOL "Build the engine benchmarks.")
set(HAYLEN_BUILD_TOOLS ON CACHE BOOL "Build the content tool \"haylen-content\".")
set(HAYLEN_CPP_TEMPLATE "${CMAKE_CURRENT_LIST_DIR}/templates/cpp/src/App.cpp" CACHE FILEPATH "The source of the starter C++ app of \"haylen app new\", which the engine tests build.")
set(HAYLEN_CPP_TEMPLATE_3D "${CMAKE_CURRENT_LIST_DIR}/templates/cpp-3d/src/App.cpp" CACHE FILEPATH "The source of the starter C++ app that draws in 3D of \"haylen app new\", which the engine tests build.")

# Tests are registered from the engine folder, so ctest needs testing enabled at the workspace root to find them.
enable_testing()
add_subdirectory(engine)

