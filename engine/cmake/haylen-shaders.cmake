set(HAYLEN_SHADER_LIBRARY_DIR "${CMAKE_CURRENT_LIST_DIR}/../shaders/include" CACHE INTERNAL "Folder of the Haylen shader library that shaders include as \"haylen/<file>\".")

include(haylen-shader-compiler)
include(haylen-shader-folder)

# The build provides the compiler that `haylen-shader-compiler.json` pins when `HAYLEN_SHADERC` names none, and configures again when the pins change.
if(CPM_SOURCE_CACHE)
  set(HAYLEN_SHADERC_CACHE "${CPM_SOURCE_CACHE}" CACHE PATH "Folder that keeps the shader compilers that the build provides.")
else()
  set(HAYLEN_SHADERC_CACHE "${CMAKE_BINARY_DIR}/tools" CACHE PATH "Folder that keeps the shader compilers that the build provides.")
endif()
if(HAYLEN_SHADERC)
  if(NOT EXISTS "${HAYLEN_SHADERC}")
    message(FATAL_ERROR "The Haylen shader compiler was not found at \"${HAYLEN_SHADERC}\". Name a build of \"haylen-shaderc\" with \"HAYLEN_SHADERC\", or leave it empty so the build provides the pinned compiler.")
  endif()
else()
  haylen_shader_compiler(HAYLEN_SHADERC "${CMAKE_CURRENT_LIST_DIR}/haylen-shader-compiler.json" "${HAYLEN_SHADERC_CACHE}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/haylen-shader-compiler.json")
endif()

# The compiler keeps every stage that it compiles here, by its code and never by a time, so a build compiles only the stages that a change reaches and the build trees of a machine share them.
set(HAYLEN_SHADER_STAGES_DIR "${HAYLEN_SHADERC_CACHE}/haylen-shader-stages" CACHE PATH "Folder where the shader compiler keeps the stages that it compiled, or empty to compile every stage in every build.")
set(HAYLEN_SHADER_STAGES_SIZE "" CACHE STRING "Size in GiB that the folder of the compiled stages keeps at most, or empty for the default of the shader compiler.")

# The folder of the shader packages that the engine reads as files, the packages of 3D, which the SDK installs in the same place next to the folder `bin` of its players and every app takes the variants it declares of.
set(HAYLEN_SHADERS_DIR "${CMAKE_BINARY_DIR}/share/haylen/shaders/haylen-shaders" CACHE INTERNAL "Folder of the shader packages of the engine that apps carry as files.")

# The Metal libraries that the shader packages of an Apple build carry next to their Metal code, for the kind of device the build compiles for at its minimum system version, so the Metal device loads the programs of the renderer instead of compiling their source when an app starts.
option(HAYLEN_COMPILE_METAL_LIBRARIES "Compile the Metal libraries of the shader packages that carry Metal code. Without them the Metal device compiles the Metal code of the packages when the app starts." ON)
set(HAYLEN_SHADER_METAL_LIBRARIES "")
set(haylen_metal_languages "${haylen_package_languages}")
list(FILTER haylen_metal_languages INCLUDE REGEX "^msl-")
if(haylen_metal_languages AND HAYLEN_COMPILE_METAL_LIBRARIES AND NOT APPLE)
  message(FATAL_ERROR "The Metal libraries of the shader packages compile only with Xcode, in an Apple build on a Mac. Leave \"${haylen_metal_languages}\" out of \"HAYLEN_SHADER_LANGUAGES\", or turn \"HAYLEN_COMPILE_METAL_LIBRARIES\" off so the packages carry the Metal code alone, which the Metal device compiles when the app starts.")
endif()
if(haylen_metal_languages AND HAYLEN_COMPILE_METAL_LIBRARIES)
  if(CMAKE_OSX_DEPLOYMENT_TARGET)
    set(haylen_metal_minimum "${CMAKE_OSX_DEPLOYMENT_TARGET}")
  endif()
  if(HAYLEN_CATALYST)
    string(REGEX REPLACE "^[^-]+-" "air64-" haylen_metal_triple "${CMAKE_CXX_COMPILER_TARGET}")
    set(HAYLEN_SHADER_METAL_LIBRARIES "msl-ios=macosx,${haylen_metal_triple}")
  else()
    # The SDK of the build records the platform it builds for, a device or a simulator, which picks the target and the language of the libraries. A build without a sysroot builds for this Mac.
    set(haylen_metal_sysroot "${CMAKE_OSX_SYSROOT}")
    if(NOT haylen_metal_sysroot)
      set(haylen_metal_sysroot macosx)
    endif()
    execute_process(COMMAND xcrun --sdk "${haylen_metal_sysroot}" --show-sdk-path OUTPUT_VARIABLE haylen_metal_sdk_path OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    file(READ "${haylen_metal_sdk_path}/SDKSettings.json" haylen_metal_sdk_settings)
    string(JSON haylen_metal_sdk GET "${haylen_metal_sdk_settings}" DefaultProperties PLATFORM_NAME)
    set(haylen_metal_platforms_macosx "macos;msl-macos")
    set(haylen_metal_platforms_iphoneos "ios;msl-ios")
    set(haylen_metal_platforms_iphonesimulator "ios;msl-ios-simulator")
    set(haylen_metal_platforms_appletvos "tvos;msl-ios")
    set(haylen_metal_platforms_appletvsimulator "tvos;msl-ios-simulator")
    set(haylen_metal_platforms_xros "xros;msl-ios")
    set(haylen_metal_platforms_xrsimulator "xros;msl-ios-simulator")
    if(NOT DEFINED haylen_metal_platforms_${haylen_metal_sdk})
      message(FATAL_ERROR "The Metal libraries of the engine have no target for the SDK \"${haylen_metal_sdk}\".")
    endif()
    list(GET haylen_metal_platforms_${haylen_metal_sdk} 0 haylen_metal_system)
    list(GET haylen_metal_platforms_${haylen_metal_sdk} 1 haylen_metal_language)
    set(haylen_metal_suffix "")
    if(haylen_metal_language STREQUAL "msl-ios-simulator")
      set(haylen_metal_suffix "-simulator")
    endif()
    if(NOT haylen_metal_minimum)
      execute_process(COMMAND xcrun -sdk ${haylen_metal_sdk} --show-sdk-version OUTPUT_VARIABLE haylen_metal_minimum OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    endif()
    set(HAYLEN_SHADER_METAL_LIBRARIES "${haylen_metal_language}=${haylen_metal_sdk},air64-apple-${haylen_metal_system}${haylen_metal_minimum}${haylen_metal_suffix}")
  endif()
  string(REGEX MATCH "=([^,]+)," haylen_metal_sdk_match "${HAYLEN_SHADER_METAL_LIBRARIES}")
  execute_process(COMMAND xcrun -sdk ${CMAKE_MATCH_1} metal --version RESULT_VARIABLE haylen_metal_result OUTPUT_QUIET ERROR_QUIET)
  if(NOT haylen_metal_result EQUAL 0)
    message(FATAL_ERROR "The Metal toolchain of Xcode for the SDK \"${CMAKE_MATCH_1}\" is missing, and Apple builds of the engine precompile the shaders of the renderer with it. Install it with \"xcodebuild -downloadComponent MetalToolchain\" and configure again.")
  endif()
endif()

# The packages that the engine embeds in an optimized Windows build made on Windows carry the bytecode of their HLSL, which the shader compiler makes with the compiler of Direct3D of the system, so Direct3D 11 compiles none of them when an app starts. The packages of 3D stay without it, since a release of an app gives it to the variants that the app keeps.
set(HAYLEN_SHADER_HLSL_BYTECODE OFF)
if(WIN32 AND CMAKE_HOST_WIN32 AND "hlsl5" IN_LIST haylen_package_languages)
  set(HAYLEN_SHADER_HLSL_BYTECODE ON)
endif()

# One shader compiler already works on every core of the machine, so Ninja runs only two at once, however many jobs a build has. The other jobs go on with the C++.
set_property(GLOBAL APPEND PROPERTY JOB_POOLS haylen-shader-compilers=2)

# The lines of the Haylen source sit inside the Metal libraries and the DXIL of a package, so with them any change that moves a line compiles both again for each stage below it.
option(HAYLEN_SHADER_SOURCE_MAPS "Give the shader packages of the engine in a Debug build the files and lines of their Haylen source, which the frame captures of GPU tools step through." OFF)

# Compiles a source of the Haylen shader language into a shader package with every variant that the source declares and the code of the shader languages that the build draws with, with the Metal libraries of an Apple build and, in the packages that the engine embeds, the bytecode of the HLSL of an optimized Windows build. With `SYMBOL` the package is embedded in the target as the static method `SYMBOL` of `haylen::core::EmbeddedFiles`, and without it the package is a file of `DIRECTORY`, or of `HAYLEN_SHADERS_DIR` without one, named after the source or after `FILE`. The property `HAYLEN_SHADER_PACKAGES` of the target lists the embedded packages, which `haylen_join_shaders` builds, and `HAYLEN_SHADER_FILES` the files, which `haylen_join_shader_files` builds. `DEPENDS` names the files of other folders that the source includes, and `WITHOUT` the features whose variants the package leaves out. The shader tool of a port with a device of its own writes the code of that device into the package through the compiler. The command line of the compiler never grows with the variants, which the source declares.
function(haylen_compile_shader target)
  cmake_parse_arguments(PARSE_ARGV 1 SHADER "" "SOURCE;SYMBOL;FILE;DIRECTORY" "DEPENDS;WITHOUT")
  get_filename_component(name "${SHADER_SOURCE}" NAME_WE)
  if(SHADER_FILE)
    set(name "${SHADER_FILE}")
  endif()
  if(SHADER_SYMBOL)
    set(output "${CMAKE_CURRENT_BINARY_DIR}/generated/shaders/${name}.shader")
  elseif(SHADER_DIRECTORY)
    set(output "${SHADER_DIRECTORY}/${name}.shader")
  else()
    set(output "${HAYLEN_SHADERS_DIR}/${name}.shader")
  endif()
  set(arguments "")
  if(HAYLEN_SHADER_STAGES_DIR)
    list(APPEND arguments --cache "${HAYLEN_SHADER_STAGES_DIR}")
    if(HAYLEN_SHADER_STAGES_SIZE)
      list(APPEND arguments --cache-size "${HAYLEN_SHADER_STAGES_SIZE}")
    endif()
  endif()

  # The step of the bytecode reads the compiled package from a file of its own, so a step that fails leaves no package behind that a later build takes for a finished one.
  set(compiled "${output}")
  set(bytecode "")
  if(HAYLEN_SHADER_HLSL_BYTECODE AND SHADER_SYMBOL AND target STREQUAL "haylen-engine")
    set(compiled "$<IF:$<CONFIG:Debug>,${output},${output}.compiled>")
    set(bytecode "$<$<NOT:$<CONFIG:Debug>>:${HAYLEN_SHADERC};${output}.compiled;--output;${output};--hlsl-bytecode;${arguments}>")
  endif()
  foreach(language IN LISTS haylen_package_languages)
    list(APPEND arguments --target "${language}")
  endforeach()
  foreach(library IN LISTS HAYLEN_SHADER_METAL_LIBRARIES)
    list(APPEND arguments --metal-library "${library}")
  endforeach()
  foreach(feature IN LISTS SHADER_WITHOUT)
    list(APPEND arguments --without "${feature}")
  endforeach()
  if("port" IN_LIST HAYLEN_GRAPHICS_APIS)
    list(GET HAYLEN_PORT_SHADER_LANGUAGES 0 port_from)
    list(APPEND arguments --port-from "${port_from}")
    foreach(part IN LISTS HAYLEN_PORT_SHADER_COMMAND)
      list(APPEND arguments --port-command "${part}")
    endforeach()
  endif()
  # A source includes the shader library and the sources of its own folder, such as a vertex stage that several programs share.
  get_filename_component(folder "${SHADER_SOURCE}" DIRECTORY)
  file(GLOB library CONFIGURE_DEPENDS "${HAYLEN_SHADER_LIBRARY_DIR}/haylen/*.glsl" "${HAYLEN_SHADER_LIBRARY_DIR}/haylen/3d/*.glsl" "${folder}/*.glsl")

  # A Debug build writes larger packages in less time, since none of them ships.
  set(fast_compression "$<$<CONFIG:Debug>:--fast-compression>")
  set(source_map "")
  if(HAYLEN_SHADER_SOURCE_MAPS)
    set(source_map "$<$<CONFIG:Debug>:--source-map>")
  endif()
  add_custom_command(
    OUTPUT "${output}"
    COMMAND "${HAYLEN_SHADERC}" "${SHADER_SOURCE}" --output "${compiled}" --include "${HAYLEN_SHADER_LIBRARY_DIR}" ${arguments} "${fast_compression}" "${source_map}"
    COMMAND "${bytecode}"
    DEPENDS "${SHADER_SOURCE}" "${HAYLEN_SHADERC}" ${library} ${SHADER_DEPENDS}
    COMMENT "Compiling the shader \"${name}\""
    JOB_POOL haylen-shader-compilers
    VERBATIM
    COMMAND_EXPAND_LISTS
    DEPENDS_EXPLICIT_ONLY
  )
  if(SHADER_SYMBOL)
    haylen_embed_file(${target} "${output}" ${SHADER_SYMBOL})
    set_property(TARGET ${target} APPEND PROPERTY HAYLEN_SHADER_PACKAGES "${output}")
  else()
    set_property(TARGET ${target} APPEND PROPERTY HAYLEN_SHADER_FILES "${output}")
  endif()
endfunction()

# Adds the target `name`, which builds every shader package that `haylen_compile_shader` embedded in a target before it and which that target depends on, and joins it to `haylen-shader-packages`.
function(haylen_join_shaders name target)
  get_target_property(packages ${target} HAYLEN_SHADER_PACKAGES)
  add_custom_target(${name} DEPENDS ${packages})
  add_dependencies(${target} ${name})
  haylen_add_shader_target(${name})
endfunction()

# Adds the target `name`, which builds the shader packages that `haylen_compile_shader` wrote as files for a target before it, and joins it to `haylen-shader-packages`. No source reads these files, so the target itself never waits for them, and a build of a library compiles none of them. Each program that opens them as it runs names them with `haylen_open_shader_files`. A mark stands for all of the files, and it keeps its time when one of them changes.
function(haylen_join_shader_files name target)
  get_target_property(files ${target} HAYLEN_SHADER_FILES)
  if(NOT files)
    set(files "")
  endif()
  set(mark "${CMAKE_CURRENT_BINARY_DIR}/generated/shaders/${name}")
  file(CONFIGURE OUTPUT "${mark}.txt" CONTENT "The build wrote the shader packages of \"${name}\".\n")
  add_custom_command(
    OUTPUT "${mark}.mark"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${mark}.txt" "${mark}.mark"
    DEPENDS "${mark}.txt" ${files}
    COMMENT "Marking the shader packages of \"${name}\" as built"
    VERBATIM
  )
  add_custom_target(${name} DEPENDS "${mark}.mark")
  set_target_properties(${name} PROPERTIES HAYLEN_SHADER_MARK "${mark}.mark")
  haylen_add_shader_target(${name})
endfunction()

# Makes a program wait for the shader packages that the given targets of `haylen_join_shader_files` build, which it opens as it runs. With Ninja the link of the program waits for them, and the program links again only when its own inputs change, so a check that compiles sources alone, such as those of GCC and clang-tidy, builds no package. The other generators order whole targets. A static library hands the wait to every program that links it, so a project that adds the engine never names the function.
function(haylen_open_shader_files target)
  get_target_property(type ${target} TYPE)
  if(type MATCHES "^(STATIC|OBJECT|INTERFACE)_LIBRARY$")
    set(property INTERFACE_LINK_DEPENDS)
  else()
    set(property LINK_DEPENDS)
  endif()
  foreach(name IN LISTS ARGN)
    if(CMAKE_GENERATOR MATCHES "Ninja")
      get_target_property(mark ${name} HAYLEN_SHADER_MARK)
      set_property(TARGET ${target} APPEND PROPERTY ${property} "${mark}")
    else()
      add_dependencies(${target} ${name})
    endif()
  endforeach()
endfunction()

# Joins a target of shader packages to `haylen-shader-packages`, which builds the packages of the whole tree and nothing else, as CI does before it compiles any C++.
function(haylen_add_shader_target name)
  if(NOT TARGET haylen-shader-packages)
    add_custom_target(haylen-shader-packages)
  endif()
  add_dependencies(haylen-shader-packages ${name})
endfunction()
