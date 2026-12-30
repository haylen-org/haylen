# The project of the dedicated server of the app, which the tooling generates from `haylen.json` and the installed desktop SDK. The file `app.cmake` holds the values of the app and builds its executable with `haylen_add_app`.
cmake_minimum_required(VERSION 3.28...4.4)
project(Server LANGUAGES C CXX)

# MSVC writes the debug information into each object instead of one PDB that every compile of a target shares, as the engine does, so parallel compiles never fail on that file and a compiler cache can keep the objects.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")

include(app.cmake)

set_target_properties(main PROPERTIES OUTPUT_NAME "${HAYLEN_APP_EXECUTABLE}")
# The engine links the C runtime of its configuration, so a server of Windows does too.
if(HAYLEN_MSVC_RUNTIME)
  set_target_properties(main PROPERTIES MSVC_RUNTIME_LIBRARY "${HAYLEN_MSVC_RUNTIME}")
endif()
# A Linux server finds its native libraries next to it and carries the C++ library of the compiler, so it runs on distributions older than the one that built it and in a slim container.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set_target_properties(main PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
  target_link_options(main PRIVATE "LINKER:--enable-new-dtags" -static-libstdc++ -static-libgcc)
endif()

# The installed server keeps its package in `app`, its native libraries next to the executable, where the engine finds them, and the helper executables, files and licenses of its plugins, with the notices of what it ships in `licenses`.
install(TARGETS main RUNTIME DESTINATION .)
install(DIRECTORY "${HAYLEN_APP_CONTENT}/" DESTINATION app)
install(DIRECTORY "${HAYLEN_APP_NATIVE}/" DESTINATION .)
install(DIRECTORY "${HAYLEN_APP_FILES}/" DESTINATION . USE_SOURCE_PERMISSIONS)
