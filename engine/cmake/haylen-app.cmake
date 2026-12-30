# The CMake API of apps: `haylen_add_app` builds the binary of an app against the engine, from the SDK that `find_package(haylen)` imports or from the engine that `add_subdirectory` adds.
# The tooling prepares the content that an app ships, the staged package of a Debug build or the protected release of a Release build with the bootstrap that the content tool writes for it, and the function places that content where the runtime of each platform reads it.
# Xcode builds the apps of every Apple platform from the projects of the tooling, so the function builds only plain macOS executables there, such as those of CMake projects that consume the engine.

include("${CMAKE_CURRENT_LIST_DIR}/haylen-prefix-maps.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/haylen-plugin-lists.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/haylen-thin-lto.cmake")

# The system frameworks that the engine needs on each Apple platform. The runtime links them, and the Apple SDK publishes them in haylen-apple.json, from which the Xcode projects of apps link them.
# Every Apple platform plays its frames from a display link of QuartzCore, and on macOS miniaudio links CoreAudio and AudioToolbox instead of opening them while it runs.
# Every Apple platform finds the fonts of the system through CoreText, Mac Catalyst reads the battery of the Mac from the power sources of IOKit, every Apple platform decodes videos with AVFoundation and CoreMedia and asks Security whether it trusts the certificate of a server, and SDL reads the keyboard layouts of macOS through Carbon and its controllers through IOKit, GameController, CoreHaptics and ForceFeedback. On visionOS the immersive spaces draw through CompositorServices and place the head through world tracking of ARKit.
set(HAYLEN_APPLE_FRAMEWORKS_MACOS AppKit Foundation Carbon CoreFoundation CoreGraphics CoreText QuartzCore Metal GameController CoreHaptics ForceFeedback AVFoundation AudioToolbox CoreAudio CoreMedia Network CoreVideo IOKit UniformTypeIdentifiers Security)
set(HAYLEN_APPLE_FRAMEWORKS_IOS Foundation UIKit CoreGraphics CoreText QuartzCore Metal GameController AVFoundation AudioToolbox CoreMedia Network CoreVideo UniformTypeIdentifiers Security)
set(HAYLEN_APPLE_FRAMEWORKS_MACCATALYST ${HAYLEN_APPLE_FRAMEWORKS_IOS} IOKit)
set(HAYLEN_APPLE_FRAMEWORKS_TVOS ${HAYLEN_APPLE_FRAMEWORKS_IOS})
set(HAYLEN_APPLE_FRAMEWORKS_VISIONOS ${HAYLEN_APPLE_FRAMEWORKS_IOS} ARKit CompositorServices)

# The system libraries that the engine needs on Android, which the engine port of the tooling checks against the libraries that the library of each app needs. The native activity, the window, the assets and the hardware buffers that the device of Vulkan draws the frames that move native views into come from `android` and the log from `log`, the context of OpenGL ES comes from EGL, through which the device of OpenGL ES loads its functions, the video streams of plugins read the pixels of bitmaps through `jnigraphics`, and videos decode through `mediandk`, whose functions of Android 9 the runtime references weakly behind checks of the version, as `__ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__` makes the headers of the NDK declare them.
set(HAYLEN_ANDROID_LIBRARIES android log EGL jnigraphics mediandk)

# Adds the system libraries and link options every runtime needs, with PUBLIC for the runtime the engine builds and INTERFACE for the one an installed SDK imports.
function(haylen_link_runtime_platform target scope)
  if(APPLE)
    if(HAYLEN_PLATFORM STREQUAL "macos")
      set(frameworks ${HAYLEN_APPLE_FRAMEWORKS_MACOS})
    elseif(CMAKE_CXX_COMPILER_TARGET MATCHES "-macabi$")
      set(frameworks ${HAYLEN_APPLE_FRAMEWORKS_MACCATALYST})
    elseif(CMAKE_SYSTEM_NAME STREQUAL "visionOS")
      set(frameworks ${HAYLEN_APPLE_FRAMEWORKS_VISIONOS})
    elseif(HAYLEN_PLATFORM STREQUAL "ios")
      set(frameworks ${HAYLEN_APPLE_FRAMEWORKS_IOS})
    else()
      set(frameworks ${HAYLEN_APPLE_FRAMEWORKS_TVOS})
    endif()
    list(TRANSFORM frameworks PREPEND "-framework ")
    target_link_libraries(${target} ${scope} ${frameworks})
  elseif(HAYLEN_PLATFORM STREQUAL "windows")
    target_link_libraries(${target} ${scope} shell32 shcore shlwapi ole32 oleaut32 advapi32 uuid dwrite mfuuid uiautomationcore)
  elseif(HAYLEN_PLATFORM STREQUAL "android")
    target_link_libraries(${target} ${scope} ${HAYLEN_ANDROID_LIBRARIES})
    # Java finds the native sides of GameActivity and of the runtime through JNI entries that nothing in the library references, so every library that links the runtime takes the entry of GameActivity and `JNI_OnLoad`, whose file holds every JNI entry of the runtime.
    target_link_options(${target} INTERFACE "LINKER:-u,Java_com_google_androidgamesdk_GameActivity_initializeNativeCode" "LINKER:-u,JNI_OnLoad")
  elseif(HAYLEN_PLATFORM STREQUAL "web")
    # The runtime exports the functions that its scripts call, which `platform/web/haylen-exports.txt` lists. The dynamic runtime of the web SDK is the main module of the side modules of plugins, which reach the engine through the tables of the plugin contract alone, so it also exports the functions of the C and C++ libraries that the engine links, which the list that the engine port writes into its tree names, as `docs/tools/build.md` describes.
    set(exports "${HAYLEN_ENGINE_DIR}/platform/web/haylen-exports.txt")
    if(HAYLEN_WEB_DYNAMIC_RUNTIME)
      target_link_options(${target} INTERFACE -sMAIN_MODULE=2 "@${HAYLEN_WEB_DYNAMIC_EXPORTS}")
      set_property(TARGET ${target} APPEND PROPERTY INTERFACE_LINK_DEPENDS "${HAYLEN_WEB_DYNAMIC_EXPORTS}")
    endif()

    target_link_options(${target} INTERFACE
      -sALLOW_MEMORY_GROWTH=1
      -sSTACK_SIZE=1048576
      -lidbfs.js
      "-sEXPORTED_RUNTIME_METHODS=[ccall,UTF8ToString,stringToNewUTF8,lengthBytesUTF8,stringToUTF8,HEAPU8,HEAPU32,HEAPF32,FS,ENV,IDBFS,addRunDependency,removeRunDependency]"
      "-sEXPORTED_FUNCTIONS=@${exports}"
      "--pre-js=${HAYLEN_VARN_DATAVIEW_SCRIPT}"
      "--pre-js=${HAYLEN_ENGINE_DIR}/platform/web/haylen-runtime.js"
      "--pre-js=${HAYLEN_ENGINE_DIR}/platform/web/haylen-page.js"
    )
    # The scripts and the list of exports go into the script of every app that links the runtime, so a change to them links the app again even when no library changed. The engine side of the runtime comes before its page side, which reaches it as it loads.
    set_property(TARGET ${target} APPEND PROPERTY INTERFACE_LINK_DEPENDS "${exports}" "${HAYLEN_VARN_DATAVIEW_SCRIPT}" "${HAYLEN_ENGINE_DIR}/platform/web/haylen-runtime.js" "${HAYLEN_ENGINE_DIR}/platform/web/haylen-page.js")
  else()
    # The window services of X11 call Xlib, its shape extension and RandR, while SDL loads the libraries of X11 and Wayland when the app starts.
    find_package(X11 REQUIRED)
    target_link_libraries(${target} ${scope} X11::X11 X11::Xext X11::Xrandr ${CMAKE_DL_LIBS} m pthread)
  endif()
endfunction()

function(haylen_setup_web_page target shell)
  if(NOT shell)
    set(shell "${HAYLEN_ENGINE_DIR}/platform/web/shell.html")
  endif()
  set_target_properties(${target} PROPERTIES SUFFIX ".html")
  target_link_options(${target} PRIVATE "--shell-file=${shell}")

  # The shell travels with the build output, next to the engine logo that the default shell shows as its icon and the splash of the engine that every page shows.
  # The runtime loads the processor of its audio output and the worker of its content store from next to its script, and a page of the Worker mode loads the page side of the runtime and the worker that runs it from there, so they travel with the build output too. They are copied after the link, so a change to one of them links the page again.
  set(files haylen-logo.svg haylen-splash.css haylen-splash.js haylen-audio-worklet.js haylen-content-store.js haylen-page.js haylen-worker.js)
  set(copies "")
  foreach(file IN LISTS files)
    list(APPEND copies COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${HAYLEN_ENGINE_DIR}/platform/web/${file}" "$<TARGET_FILE_DIR:${target}>/${file}")
  endforeach()
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${shell}" "$<TARGET_FILE_DIR:${target}>/${target}.shell.html"
    ${copies}
    VERBATIM
  )
  set_property(TARGET ${target} PROPERTY HAYLEN_WEB_PAGE_FILES ${files})
  list(TRANSFORM files PREPEND "${HAYLEN_ENGINE_DIR}/platform/web/")
  set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${shell}" ${files})
endfunction()

# Places the content of an app next to its binary, where the runtime opens it as the folder `app`: a link to the staged package of a Debug build, so the files that the tooling stages again show up without a build of the app, and a copy of a protected release. Every build looks whether the release changed, since a new one mostly leaves the bootstrap as it is and the app without a link.
function(haylen_place_content target content destination release)
  if(release)
    add_custom_target(${target}-release
      COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${content}" "-DDESTINATION=${destination}" -P "${HAYLEN_CMAKE_DIR}/haylen-copy-release.cmake"
      COMMENT "Placing the protected release of \"${target}\""
      VERBATIM
    )
    add_dependencies(${target} ${target}-release)
    return()
  endif()
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${content}" "-DDESTINATION=${destination}" -P "${HAYLEN_CMAKE_DIR}/haylen-link-content.cmake"
    VERBATIM
  )
endfunction()

# Stops a release configuration of an app that draws in 3D and whose package holds no shader packages, since only the other configurations carry the full ones of the engine.
function(haylen_require_shaders target content shaders configuration)
  if(IS_DIRECTORY "${content}/haylen-shaders" OR NOT configuration MATCHES "^(Release|MinSizeRel|RelWithDebInfo)$")
    return()
  endif()
  get_filename_component(shader_root "${shaders}" DIRECTORY)
  message(FATAL_ERROR "The app \"${target}\" draws in 3D, and its \"CONTENT\" \"${content}\" holds no shader packages in \"haylen-shaders\". Write the ones that its \"haylen.json\" needs with \"haylen-content shaders --app ${content} --sdk ${shader_root} --output ${content}\", the content tool of the desktop SDK.")
endfunction()

# Places the staged package of an app that draws in 3D next to its binary, with the full shader packages of the engine where the package holds none, as `haylen-carry-shaders.cmake` describes. Every build looks at the package, since the tooling or the project may write its own packages later.
function(haylen_carry_shaders target content destination shaders)
  add_custom_target(${target}-package
    COMMAND "${CMAKE_COMMAND}" "-DTARGET=${target}" "-DSOURCE=${content}" "-DDESTINATION=${destination}" "-DSHADERS=${shaders}" "-DCONFIG=$<CONFIG>" -P "${HAYLEN_CMAKE_DIR}/haylen-carry-shaders.cmake"
    COMMENT "Placing the package of \"${target}\""
    VERBATIM
  )
  if(TARGET haylen-shader-files)
    add_dependencies(${target}-package haylen-shader-files)
  endif()
  add_dependencies(${target} ${target}-package)
endfunction()

# Preloads the full shader packages of the engine into the page of an app that draws in 3D and whose package holds none, which only a build that is no release does.
function(haylen_preload_shaders target content shaders)
  if(IS_DIRECTORY "${content}/haylen-shaders")
    return()
  endif()
  haylen_require_shaders(${target} "${content}" "${shaders}" "${CMAKE_BUILD_TYPE}")
  target_link_options(${target} PRIVATE "--preload-file=${shaders}@/app/haylen-shaders")
  if(TARGET haylen-shader-files)
    add_dependencies(${target} haylen-shader-files)
  endif()
endfunction()

# Windows apps embed the application manifest of the engine, which selects the Common Controls of version 6 for the controls that native libraries show and UTF-8 as the code page of the process. They run in the windows subsystem, or in the console subsystem with a console of their own, which starts at the same entry point of the runtime.
function(haylen_setup_windows_app target console)
  if(NOT WIN32)
    return()
  endif()
  set_target_properties(${target} PROPERTIES VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:${target}>")
  if(console)
    target_link_options(${target} PRIVATE "/ENTRY:WinMainCRTStartup")
  else()
    set_target_properties(${target} PROPERTIES WIN32_EXECUTABLE ON)
  endif()
  target_sources(${target} PRIVATE "${HAYLEN_ENGINE_DIR}/platform/windows/haylen.manifest")
endfunction()

# Builds a release without symbols, which stay in the folder `symbols/<target>` of the build tree for crash reports with the file and line of each instruction of the app and of the engine, whose Release SDKs keep them: a dSYM on macOS, the source map and the symbol map of the WebAssembly module of Emscripten, the PDB on Windows, the library as it links on Android, whose Gradle build strips the library that it packs, and a debug file that the stripped binary names elsewhere.
function(haylen_harden_release target)
  set(folder "${CMAKE_BINARY_DIR}/symbols/${target}")
  file(MAKE_DIRECTORY "${folder}")
  if(MSVC)
    set_target_properties(${target} PROPERTIES MSVC_DEBUG_INFORMATION_FORMAT Embedded)
  elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(${target} PRIVATE -g1)
  else()
    target_compile_options(${target} PRIVATE -gline-tables-only)
  endif()
  haylen_thin_lto_options(thin_lto)
  target_link_options(${target} PRIVATE ${thin_lto})
  if(APPLE)
    # The link-time optimization of the engine writes its objects where dsymutil reads their debug information.
    target_link_options(${target} PRIVATE "LINKER:-dead_strip" "LINKER:-object_path_lto,${CMAKE_CURRENT_BINARY_DIR}/lto/${target}")
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND xcrun dsymutil "$<TARGET_FILE:${target}>" -o "${folder}/$<TARGET_FILE_NAME:${target}>.dSYM"
      COMMAND xcrun strip "$<TARGET_FILE:${target}>"
      VERBATIM
    )
  elseif(EMSCRIPTEN)
    # The source map keeps every optimization of the link, which DWARF would limit, and the shipped module drops the address of the map, which never reaches the site. Emscripten minifies the runtime it links, and the scripts next to the page go through the terser it ships.
    target_link_options(${target} PRIVATE -gsource-map --emit-symbol-map)
    execute_process(COMMAND "${EMSCRIPTEN_ROOT_PATH}/em-config${EMCC_SUFFIX}" LLVM_ROOT OUTPUT_VARIABLE llvm_root OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    find_program(HAYLEN_WASM_OBJCOPY llvm-objcopy HINTS "${llvm_root}" NO_DEFAULT_PATH REQUIRED)
    set(terser "${EMSCRIPTEN_ROOT_PATH}/node_modules/terser/bin/terser")
    set(module "$<TARGET_FILE_DIR:${target}>/$<TARGET_FILE_BASE_NAME:${target}>.wasm")
    get_target_property(files ${target} HAYLEN_WEB_PAGE_FILES)
    list(FILTER files INCLUDE REGEX "\\.js$")
    set(scripts "")
    foreach(file IN LISTS files)
      set(script "$<TARGET_FILE_DIR:${target}>/${file}")
      list(APPEND scripts COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} "${terser}" "${script}" --compress --mangle --output "${script}")
    endforeach()
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E rename "$<TARGET_FILE:${target}>.symbols" "${folder}/$<TARGET_FILE_NAME:${target}>.symbols"
      COMMAND "${CMAKE_COMMAND}" -E rename "${module}.map" "${folder}/$<TARGET_FILE_BASE_NAME:${target}>.wasm.map"
      COMMAND "${HAYLEN_WASM_OBJCOPY}" --remove-section=sourceMappingURL "${module}"
      ${scripts}
      VERBATIM
    )
  elseif(MSVC)
    target_link_options(${target} PRIVATE /DEBUG /OPT:REF /OPT:ICF)
    set_target_properties(${target} PROPERTIES PDB_OUTPUT_DIRECTORY "${folder}")
  elseif(ANDROID)
    target_link_options(${target} PRIVATE "LINKER:--gc-sections")
    # The library exports only the entry points that Java and GameActivity look up.
    file(WRITE "${folder}/exports.map" "{\n  global:\n    JNI_OnLoad;\n    Java_*;\n    GameActivity_onCreate;\n  local:\n    *;\n};\n")
    target_link_options(${target} PRIVATE "LINKER:--version-script=${folder}/exports.map")
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${target}>" "${folder}/$<TARGET_FILE_NAME:${target}>"
      VERBATIM
    )
  else()
    target_link_options(${target} PRIVATE "LINKER:--gc-sections")
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND "${CMAKE_OBJCOPY}" --only-keep-debug "$<TARGET_FILE:${target}>" "${folder}/$<TARGET_FILE_NAME:${target}>.debug"
      COMMAND "${CMAKE_OBJCOPY}" --strip-all "--add-gnu-debuglink=${folder}/$<TARGET_FILE_NAME:${target}>.debug" "$<TARGET_FILE:${target}>"
      VERBATIM
    )
  endif()
endfunction()

# Builds the binary of an app:
#   haylen_add_app(<target> LUA|CPP [WITH_LUA] [CONSOLE] [SERVER] [SOURCES <files>...] [PLUGINS <ids>...] [CONTENT <folder>] [BOOTSTRAP <file>] [WEB_SHELL <file>])
# - `LUA` links the Lua player of `haylen::player`, which defines the app, and `CPP` compiles the `SOURCES`, which define `haylen::core::Application::create` and `configureProcess`.
# - `WITH_LUA` links the Lua layer of `haylen::lua` into a C++ app whose application runs Lua, and a C++ app without it holds nothing of Lua.
# - `CONSOLE` builds a Windows app in the console subsystem, which opens a console with the app, and the other systems ignore it.
# - `SERVER` builds the app as a dedicated server of the desktops, a console program that links the server of `haylen::server` instead of the runtime and plays the app without a window, a GPU or an audio device.
# - `PLUGINS` names the optional built-in plugins that the app links by their ids, such as `haylen.physics2d`, or none, and the function writes the lists that the engine asks of the program of an app from them. An app without the option defines `AppPlugins::getEntries`, `AppPlugins::getBuiltIns`, `AppNativeLibraries::add` and, when it runs Lua, `AppModules::getEntries` itself, as one with plugins or native libraries of its own does.
# - `CONTENT` is the folder that the app ships, the staged package of a Debug build or the protected release of a Release build. Every app needs it, besides a Debug build for the web whose page hands over the package.
# - `BOOTSTRAP` is the bootstrap source that the content tool writes for a protected release, which the binary compiles in and which makes the build a release build without symbols.
# - `WEB_SHELL` is the page of a web app, by default the shell of the engine.
# On desktops the app is an executable with its content in the folder `app` next to it, on Android the shared library that the activity loads while Gradle takes the content into the assets, and on the web a page that preloads its package or, for a release, streams it from the folder `app` next to it. A port builds the app with the function that `APP_FUNCTION` of its `haylen_port` names.
function(haylen_add_app target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "LUA;CPP;WITH_LUA;CONSOLE;SERVER" "CONTENT;BOOTSTRAP;WEB_SHELL" "SOURCES;PLUGINS")
  # The option without an id names no optional plugin.
  set(writes_lists OFF)
  if(DEFINED arg_PLUGINS OR "PLUGINS" IN_LIST arg_KEYWORDS_MISSING_VALUES)
    set(writes_lists ON)
    list(REMOVE_ITEM arg_KEYWORDS_MISSING_VALUES PLUGINS)
  endif()
  if(arg_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "The app \"${target}\" passes \"${arg_UNPARSED_ARGUMENTS}\" to \"haylen_add_app\", which takes \"LUA\" or \"CPP\", \"WITH_LUA\", \"CONSOLE\", \"SERVER\", \"SOURCES\", \"PLUGINS\", \"CONTENT\", \"BOOTSTRAP\" and \"WEB_SHELL\".")
  endif()
  if(arg_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR "The app \"${target}\" passes \"${arg_KEYWORDS_MISSING_VALUES}\" to \"haylen_add_app\" without a value. Give it one, such as through a variable that is set, or leave it out.")
  endif()
  if(arg_SERVER AND NOT TARGET haylen::server)
    message(FATAL_ERROR "The app \"${target}\" builds as a dedicated server, which only the engine of the desktops holds. Build it with the SDK of Windows, Linux or macOS.")
  endif()
  if(arg_LUA STREQUAL arg_CPP)
    message(FATAL_ERROR "The app \"${target}\" names its kind with exactly one of \"LUA\", for the Lua player of the engine, and \"CPP\", for sources that define \"haylen::core::Application::create\" and \"configureProcess\".")
  endif()
  if(arg_LUA AND arg_SOURCES)
    message(FATAL_ERROR "The Lua app \"${target}\" runs the Lua player of the engine, which defines the app, so it takes no \"SOURCES\". Make it a \"CPP\" app to compile sources of its own.")
  endif()
  if(arg_LUA AND arg_WITH_LUA)
    message(FATAL_ERROR "The Lua app \"${target}\" links the Lua layer through the Lua player, so \"WITH_LUA\" belongs only to a \"CPP\" app.")
  endif()
  if(arg_CPP AND NOT arg_SOURCES)
    message(FATAL_ERROR "The C++ app \"${target}\" needs \"SOURCES\" that define \"haylen::core::Application::create\" and \"configureProcess\".")
  endif()
  if(NOT arg_CONTENT AND (NOT EMSCRIPTEN OR arg_BOOTSTRAP))
    message(FATAL_ERROR "The app \"${target}\" needs \"CONTENT\", the folder of the staged package or of the protected release that it ships. Only a web app whose page hands over the package leaves it out.")
  endif()
  set(content "")
  if(arg_CONTENT)
    get_filename_component(content "${arg_CONTENT}" ABSOLUTE)
  endif()
  if(content AND NOT IS_DIRECTORY "${content}")
    message(FATAL_ERROR "The \"CONTENT\" of the app \"${target}\" names \"${content}\", which is no folder. Prepare the app first, which stages its content.")
  endif()
  # The paths of the app count from the folder of its project, as its sources do.
  set(release OFF)
  set(bootstrap "")
  if(arg_BOOTSTRAP)
    set(release ON)
    get_filename_component(bootstrap "${arg_BOOTSTRAP}" ABSOLUTE)
    if(NOT EXISTS "${bootstrap}" OR IS_DIRECTORY "${bootstrap}")
      message(FATAL_ERROR "The \"BOOTSTRAP\" of the app \"${target}\" names \"${bootstrap}\", which is no file. The content tool writes it with the protected release of the app.")
    endif()
  endif()
  # A binary with a bootstrap plays only its own release, and one without it opens none.
  if(release AND NOT EXISTS "${content}/app.hmanifest")
    message(FATAL_ERROR "The app \"${target}\" has a \"BOOTSTRAP\", and its \"CONTENT\" \"${content}\" is no protected release, since it holds no \"app.hmanifest\". Name the folder of the release that the content tool wrote with the bootstrap.")
  endif()
  if(content AND NOT release AND EXISTS "${content}/app.hmanifest")
    message(FATAL_ERROR "The \"CONTENT\" of the app \"${target}\" names the protected release \"${content}\", which only a binary with its bootstrap opens. Name the bootstrap that the content tool wrote with the release in \"BOOTSTRAP\".")
  endif()
  set(shell "")
  if(arg_WEB_SHELL)
    get_filename_component(shell "${arg_WEB_SHELL}" ABSOLUTE)
    if(NOT EXISTS "${shell}" OR IS_DIRECTORY "${shell}")
      message(FATAL_ERROR "The \"WEB_SHELL\" of the app \"${target}\" names \"${shell}\", which is no file. Name the HTML page of the app, or leave it out for the shell of the engine.")
    endif()
  endif()

  set(sources ${arg_SOURCES})
  if(release)
    list(APPEND sources "${bootstrap}")
  endif()
  if(writes_lists)
    set(runs_lua OFF)
    if(arg_LUA OR arg_WITH_LUA)
      set(runs_lua ON)
    endif()
    set(lists "${CMAKE_CURRENT_BINARY_DIR}/haylen-app/${target}/AppLists.cpp")
    haylen_write_app_lists(${target} "${lists}" ${runs_lua} ${arg_PLUGINS})
    list(APPEND sources "${lists}")
  endif()
  set(libraries haylen::runtime)
  if(arg_SERVER)
    set(libraries haylen::server)
  endif()
  if(arg_LUA)
    list(APPEND libraries haylen::player)
  elseif(arg_WITH_LUA)
    list(APPEND libraries haylen::lua)
  endif()
  # A build of the engine keeps each optional plugin in a library of its own, while the engine library of an SDK holds them all.
  foreach(id IN LISTS arg_PLUGINS)
    haylen_plugin_names("${id}" plugin_target plugin_option)
    if(TARGET ${plugin_target})
      list(APPEND libraries ${plugin_target})
    endif()
  endforeach()

  if(HAYLEN_PORT_PLATFORM)
    if(NOT HAYLEN_PORT_APP_FUNCTION)
      message(FATAL_ERROR "The port of the platform \"${HAYLEN_PORT_PLATFORM}\" builds no apps, since its \"haylen_port\" names no \"APP_FUNCTION\".")
    endif()
    set(release_flag "")
    if(release)
      set(release_flag RELEASE)
    endif()
    cmake_language(CALL "${HAYLEN_PORT_APP_FUNCTION}" ${target} SOURCES ${sources} LIBRARIES ${libraries} CONTENT "${content}" ${release_flag})
    return()
  endif()
  if(APPLE AND NOT HAYLEN_PLATFORM STREQUAL "macos")
    message(FATAL_ERROR "The app \"${target}\" builds for \"${HAYLEN_PLATFORM}\", whose apps Xcode builds from the Apple project that the tooling generates, so \"haylen_add_app\" builds only plain macOS executables on Apple platforms.")
  endif()

  # The drivers of a laptop with two GPUs read which one the app wants from variables of the executable itself, and the macOS runtime leaves main to the executable, which enters it through haylen_main, while the server holds its own entry point and draws on no GPU.
  if(WIN32 AND NOT arg_SERVER)
    list(APPEND sources "${HAYLEN_ENGINE_DIR}/src/gpu/windows/AdapterPreferenceExports.cpp")
  elseif(APPLE AND NOT arg_SERVER)
    list(APPEND sources "${HAYLEN_ENGINE_DIR}/src/runtime/apple/Program.cpp")
  endif()

  # The generator expression keeps multi-config generators such as Xcode and Visual Studio from adding a folder per configuration.
  if(ANDROID)
    add_library(${target} SHARED ${sources})
    set_target_properties(${target} PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/${target}/$<0:>")
    # The library of an app records only the system libraries whose symbols it uses, which the tooling checks against the libraries of the engine in `haylen-android.json` of the SDK.
    target_link_options(${target} PRIVATE "LINKER:--as-needed")
  else()
    add_executable(${target} ${sources})
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/${target}/$<0:>")
  endif()
  target_link_libraries(${target} PRIVATE ${libraries})
  # A Lua app may compile no source, so the language of the engine links it.
  set_target_properties(${target} PROPERTIES LINKER_LANGUAGE CXX)
  # The app names the folders of the machine that builds it by fixed names, as the engine does: the toolchain as `haylen-prefix-maps.cmake` names it, the headers of an installed SDK, which `HAYLEN_SDK_DIR` names, as `sdk/`, the files of the engine that it compiles as `engine/`, its project and the folder of its sources, which `HAYLEN_APP_SOURCE_DIR` names for a project that the tooling generates, as `app/`, its build tree as `build/` and the folder of each compile as `.`. A later map wins, so the files of the engine inside the SDK take `engine/`. MSVC has no such option.
  if(NOT MSVC)
    haylen_toolchain_prefix_maps(app_maps)
    list(APPEND app_maps "-fdebug-prefix-map=${CMAKE_BINARY_DIR}=.")
    if(HAYLEN_SDK_DIR)
      list(APPEND app_maps "-ffile-prefix-map=${HAYLEN_SDK_DIR}/=sdk/")
    endif()
    list(APPEND app_maps "-ffile-prefix-map=${HAYLEN_ENGINE_DIR}/=engine/" "-ffile-prefix-map=${CMAKE_SOURCE_DIR}/=app/")
    if(HAYLEN_APP_SOURCE_DIR)
      list(APPEND app_maps "-ffile-prefix-map=${HAYLEN_APP_SOURCE_DIR}/=app/")
    endif()
    list(APPEND app_maps "-ffile-prefix-map=${CMAKE_BINARY_DIR}/=build/")
    target_compile_options(${target} PRIVATE ${app_maps})
  endif()

  if(EMSCRIPTEN)
    haylen_setup_web_page(${target} "${shell}")
  endif()
  set(shaders "")
  if("haylen.graphics3d" IN_LIST arg_PLUGINS AND NOT release)
    set(shaders "${HAYLEN_SHADERS_DIR}")
  endif()
  if(EMSCRIPTEN AND release)
    # The page of a release downloads its manifests and its app domain before the app starts and streams the rest from the folder `app` next to it.
    haylen_place_content(${target} "${content}" "$<TARGET_FILE_DIR:${target}>/app" ON)
  elseif(EMSCRIPTEN)
    # The link preloads the package into the page, so a change to a file of the package links the page again. Without content, the page hands the package over itself.
    if(content)
      target_link_options(${target} PRIVATE "--preload-file=${content}@/app")
      file(GLOB_RECURSE package_files CONFIGURE_DEPENDS "${content}/*")
      set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${package_files})
      if(shaders)
        haylen_preload_shaders(${target} "${content}" "${shaders}")
      endif()
    endif()
  elseif(NOT ANDROID)
    if(shaders)
      haylen_carry_shaders(${target} "${content}" "$<TARGET_FILE_DIR:${target}>/app" "${shaders}")
    else()
      haylen_place_content(${target} "${content}" "$<TARGET_FILE_DIR:${target}>/app" ${release})
    endif()
    if(NOT arg_SERVER)
      haylen_setup_windows_app(${target} "${arg_CONSOLE}")
    elseif(WIN32)
      # The server defines `main`, so it links as a plain console program with the manifest of every Windows app.
      target_sources(${target} PRIVATE "${HAYLEN_ENGINE_DIR}/platform/windows/haylen.manifest")
    endif()
  endif()

  if(release)
    haylen_harden_release(${target})
  endif()
endfunction()
