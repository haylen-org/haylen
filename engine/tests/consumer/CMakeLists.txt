cmake_minimum_required(VERSION 3.28...4.4)

project(haylen-consumer LANGUAGES C CXX)

# A project of its own that adds the engine the way another repository does, through `add_subdirectory`, CPM or the installed SDK, and builds a C++ app against its public headers. The command `haylen engine consumers` builds it in each way.
set(HAYLEN_CONSUMER_MODE "subdirectory" CACHE STRING "How the project adds the engine: \"subdirectory\", \"cpm\" or \"package\".")
set_property(CACHE HAYLEN_CONSUMER_MODE PROPERTY STRINGS subdirectory cpm package)
set(engine "${CMAKE_CURRENT_LIST_DIR}/../..")

if(HAYLEN_CONSUMER_MODE STREQUAL "subdirectory")
  add_subdirectory("${engine}" haylen)
elseif(HAYLEN_CONSUMER_MODE STREQUAL "cpm")
  include("${engine}/cmake/cpm.cmake")
  CPMAddPackage(NAME haylen SOURCE_DIR "${engine}")
elseif(HAYLEN_CONSUMER_MODE STREQUAL "package")
  find_package(haylen REQUIRED)
else()
  message(FATAL_ERROR "The variable \"HAYLEN_CONSUMER_MODE\" is \"subdirectory\", \"cpm\" or \"package\", not \"${HAYLEN_CONSUMER_MODE}\".")
endif()

# The project stages the package of the app next to its build, as the tooling stages the package of every app, so nothing else of the project folder ships.
set(package "${CMAKE_CURRENT_BINARY_DIR}/package")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/haylen.json" DESTINATION "${package}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/haylen.json")

haylen_add_app(haylen-consumer CPP
  SOURCES ConsumerApp.cpp
  PLUGINS
  CONTENT "${package}"
)

# A project that adds the engine from its sources also builds the app as a program of the headless player, which `haylen engine consumers` runs on the headless platform, while the installed SDK has the dedicated server alone, which plays without a window too.
set(programs haylen-consumer)
if(TARGET haylen::headless-player)
  add_executable(haylen-consumer-headless ConsumerApp.cpp HeadlessLists.cpp)
  target_link_libraries(haylen-consumer-headless PRIVATE haylen::headless-player)
  set_target_properties(haylen-consumer-headless PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  list(APPEND programs haylen-consumer-headless)
endif()

# A Lua app names the optional plugins that its program links. It plays as a dedicated server, which `haylen engine consumers` runs in every way: its script finds a path with the plugins that it names and fails when the program holds another one.
set(lua_package "${CMAKE_CURRENT_BINARY_DIR}/lua-package")
file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/haylen.json" "${CMAKE_CURRENT_SOURCE_DIR}/source" DESTINATION "${lua_package}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/source/main.lua")
haylen_add_app(haylen-consumer-lua LUA SERVER
  PLUGINS haylen.navigation3d haylen.navigation3d.recast
  CONTENT "${lua_package}"
)

# The installed SDK holds everything that a built-in plugin compiles against, so a plugin of any project can do what one of the engine does. The project compiles two of them on its own, each from a folder of its build that holds the sources of that plugin, with the headers that it shares with the plugin of the other dimension, and nothing else of `engine/src`, so a source that includes another private header of the engine stops the build. The app links every object of both, so one that the engine brought too would stop the link.
function(consumer_add_plugin target folder)
  cmake_parse_arguments(PARSE_ARGV 2 plugin "" "SHARED;WITHOUT" "")
  set(root "${CMAKE_CURRENT_BINARY_DIR}/plugins/${target}")
  file(GLOB_RECURSE files RELATIVE "${engine}/src" CONFIGURE_DEPENDS "${engine}/src/${folder}/*.cpp" "${engine}/src/${folder}/*.hpp" "${engine}/src/${plugin_SHARED}/*.hpp")
  if(plugin_WITHOUT)
    list(FILTER files EXCLUDE REGEX "^${folder}/${plugin_WITHOUT}/")
  endif()

  file(GLOB_RECURSE stale RELATIVE "${root}" "${root}/*")
  list(REMOVE_ITEM stale ${files})
  foreach(file IN LISTS stale)
    file(REMOVE "${root}/${file}")
  endforeach()

  set(sources)
  foreach(file IN LISTS files)
    configure_file("${engine}/src/${file}" "${root}/${file}" COPYONLY)
    if(file MATCHES "\\.cpp$")
      list(APPEND sources "${root}/${file}")
    endif()
  endforeach()

  add_library(${target} STATIC ${sources})
  target_include_directories(${target} PRIVATE "${root}")
  target_link_libraries(${target} PUBLIC haylen::engine)
endfunction()

if(HAYLEN_CONSUMER_MODE STREQUAL "package")
  consumer_add_plugin(consumer-physics2d 2d/physics SHARED physics WITHOUT box2d)
  consumer_add_plugin(consumer-navigation2d 2d/navigation SHARED navigation)
  haylen_add_app(haylen-consumer-server CPP SERVER
    SOURCES PluginsApp.cpp
    CONTENT "${package}"
  )
  target_link_libraries(haylen-consumer-server PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,consumer-physics2d,consumer-navigation2d>")
  list(APPEND programs haylen-consumer-server)
endif()

# A C++ app without Lua links nothing of the Lua layer, so the build fails when a program holds a symbol of Lua. The linker of MSVC keeps no symbols in the program and lists them in its map instead.
foreach(program IN LISTS programs)
  if(MSVC)
    set(symbols "${CMAKE_CURRENT_BINARY_DIR}/${program}.map")
    target_link_options(${program} PRIVATE "/MAP:${symbols}")
    set(lister "")
  else()
    set(symbols "$<TARGET_FILE:${program}>")
    set(lister "${CMAKE_NM}")
  endif()
  add_custom_command(TARGET ${program} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=${program}" "-DSYMBOLS=${symbols}" "-DLISTER=${lister}" -P "${CMAKE_CURRENT_SOURCE_DIR}/check-lua-symbols.cmake"
    VERBATIM
  )
endforeach()
