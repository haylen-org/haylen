# The source cache keeps a patched package under a key made of the hash of its archive and the contents of its patches, so an edited patch reaches every checkout that already holds the package, and checkouts in other folders share it.
# The patches are configure dependencies, so a build tree reconfigures and fetches the package under its new key when a patch changes.
function(haylen_patched_package_key variable archive_hash)
  set(contents "${archive_hash}")
  foreach(patch IN LISTS ARGN)
    file(SHA256 "${patch}" patch_hash)
    string(APPEND contents ";${patch_hash}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${patch}")
  endforeach()
  string(SHA256 key "${contents}")
  string(SUBSTRING "${key}" 0 16 key)
  set(${variable} "${key}" PARENT_SCOPE)
endfunction()

# Windows machines often put the patch of Strawberry Perl first on the path, an old version that crashes on the patches of SDL, so the patches of dependencies take the patch that Git for Windows installs next to it, which CPM finds only when the path holds no other.
if(CMAKE_HOST_WIN32 AND NOT PATCH_EXECUTABLE)
  find_package(Git QUIET)
  if(GIT_EXECUTABLE)
    get_filename_component(haylen_git_folder "${GIT_EXECUTABLE}" DIRECTORY)
    find_program(PATCH_EXECUTABLE patch HINTS "${haylen_git_folder}/../usr/bin" "${haylen_git_folder}/../../usr/bin" NO_DEFAULT_PATH)
  endif()
endif()

haylen_license(haylen NAME "Haylen" SPDX MIT FILES "${CMAKE_CURRENT_LIST_DIR}/../../LICENSE" TARGETS haylen-engine)

# Varn uses nlohmann/json too, so it is resolved here first and Varn reuses it.
CPMAddPackage(
  NAME nlohmann_json
  VERSION 3.12.0
  URL "https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz"
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
  OPTIONS "JSON_BuildTests OFF" "JSON_Install OFF"
  SYSTEM YES
)
haylen_license(nlohmann-json NAME "JSON for Modern C++" SPDX MIT FILES "${nlohmann_json_SOURCE_DIR}/LICENSE.MIT" TARGETS nlohmann_json PACKAGES nlohmann_json)

if(HAYLEN_PLATFORM STREQUAL "android")
  set(HAYLEN_VARN_TARGET "android")
elseif(HAYLEN_PLATFORM STREQUAL "web")
  set(HAYLEN_VARN_TARGET "wasm")
else()
  set(HAYLEN_VARN_TARGET "cli")
endif()

# The thread sanitizer cannot follow the `_longjmp` that a yield of Lua takes, so its builds tell Varn to keep yields as exceptions.
if(HAYLEN_SANITIZERS STREQUAL "THREAD")
  set(HAYLEN_VARN_SANITIZE "thread")
else()
  set(HAYLEN_VARN_SANITIZE "")
endif()

# A port builds the target `port` of Varn with the drivers that its `haylen_port` names, every other driver being the one that needs nothing of the system, such as the event loop that the frames pump, the sources of its external drivers and worker pools on threads of their own wherever the platform has threads.
if(HAYLEN_PORT_PLATFORM)
  set(HAYLEN_VARN_TARGET "port")
  set(VARN_THREADS ${HAYLEN_THREADS} CACHE BOOL "The worker pools of Varn on threads of their own, which follow the threads of the port." FORCE)
  # Each configuration takes the drivers from the `haylen_port` of that moment, so a driver that the port no longer names goes back to the default of the target `port` of Varn rather than keeping a value of an earlier configuration.
  foreach(driver IN ITEMS SOCKET HTTP_CLIENT HTTP_SERVER CRYPTO PROCESS FFI FS LOG JSON XML)
    unset(VARN_${driver}_DRIVER CACHE)
    unset(VARN_${driver}_DRIVER_SOURCES CACHE)
  endforeach()
  unset(VARN_ENABLE_TLS CACHE)
  set(VARN_EVENT_LOOP_DRIVER "PUMP" CACHE STRING "The event loop of Varn, which the port may name." FORCE)
  # The callbacks of the module `ffi` are closures that write code into memory, so a port that does not allow `executableMemory` builds Varn without them, as it builds the native callbacks of the engine.
  if("executableMemory" IN_LIST HAYLEN_CAPABILITIES)
    set(VARN_FFI_CLOSURES ON CACHE BOOL "The callbacks of the ffi module of Varn, which follow the executable memory of the port." FORCE)
  else()
    set(VARN_FFI_CLOSURES OFF CACHE BOOL "The callbacks of the ffi module of Varn, which follow the executable memory of the port." FORCE)
  endif()
  foreach(driver IN LISTS HAYLEN_PORT_VARN_DRIVERS)
    string(REGEX MATCH "^([A-Z_]+)=(.+)$" matched "${driver}")
    if(CMAKE_MATCH_1 STREQUAL "TLS")
      set(VARN_ENABLE_TLS ${CMAKE_MATCH_2} CACHE BOOL "TLS of Varn, which the port names." FORCE)
    else()
      set(VARN_${CMAKE_MATCH_1}_DRIVER "${CMAKE_MATCH_2}" CACHE STRING "A driver of Varn, which the port names." FORCE)
    endif()
  endforeach()
  set(haylen_varn_external_drivers "")
  foreach(source IN LISTS HAYLEN_PORT_VARN_DRIVER_SOURCES)
    string(REGEX MATCH "^([A-Z_]+)=(.+)$" matched "${source}")
    list(APPEND haylen_varn_sources_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
    list(APPEND haylen_varn_external_drivers ${CMAKE_MATCH_1})
  endforeach()
  list(REMOVE_DUPLICATES haylen_varn_external_drivers)
  foreach(driver IN LISTS haylen_varn_external_drivers)
    set(VARN_${driver}_DRIVER_SOURCES "${haylen_varn_sources_${driver}}" CACHE STRING "The sources of an external driver of Varn, which the port names." FORCE)
  endforeach()
endif()

# The engine links the static core of Varn, which the `cli` target builds, and Varn picks the HTTP driver of every platform itself: the URL Loading System on iOS, tvOS and Mac Catalyst, the Android stack on Android and the fetch of the browser on the web.
set(varn_patches "${CMAKE_CURRENT_LIST_DIR}/patches/varn-http-hold.patch")
set(varn_hash 9e3fec493971aecf80c74e1c54bad500fd6d1da355f46521864ba8b399d9aab0)
haylen_patched_package_key(varn_cache_key ${varn_hash} ${varn_patches})
CPMAddPackage(
  NAME varn
  URL "https://github.com/varn-org/varn/archive/e9a7de03cfd312d991615e8ed84902a214459227.tar.gz"
  URL_HASH SHA256=${varn_hash}
  PATCHES ${varn_patches}
  CUSTOM_CACHE_KEY ${varn_cache_key}
  OPTIONS "VARN_TARGET ${HAYLEN_VARN_TARGET}" "VARN_BUILD_TESTS OFF" "VARN_SANITIZE ${HAYLEN_VARN_SANITIZE}"
  EXCLUDE_FROM_ALL YES
  SYSTEM YES
)

# Varn names the licenses of what it links, such as the Lua and the OpenSSL that every app carries through it, and they join those of the engine.
get_property(varn_licenses GLOBAL PROPERTY VARN_LICENSES)
foreach(id IN LISTS varn_licenses)
  foreach(part IN ITEMS NAME SPDX FILE TARGETS PACKAGES)
    get_property(varn_license_${part} GLOBAL PROPERTY "VARN_LICENSE_${part}_${id}")
  endforeach()
  haylen_license(${id} NAME "${varn_license_NAME}" SPDX "${varn_license_SPDX}" FILES "${varn_license_FILE}" TARGETS ${varn_license_TARGETS} PACKAGES ${varn_license_PACKAGES})
endforeach()

# The page shares data views with the engine through the class `VarnDataView` of Varn, which every web build links before the runtime of the page.
set(HAYLEN_VARN_DATAVIEW_SCRIPT "${varn_SOURCE_DIR}/src/wasm/varn-dataview.js" CACHE INTERNAL "The JavaScript class of Varn data views.")

# Varn builds its own code, the Lua it vendors and libuv with the warning flags of their projects, which MSVC answers with hundreds of warnings in code the engine does not own.
set(varn_compiled_targets varn-runtime varn-core varn-vendor-lua)
if(TARGET uv_a)
  list(APPEND varn_compiled_targets uv_a)
endif()
haylen_disable_warnings(${varn_compiled_targets})
# The containers of the standard library mark the room they leave unused for AddressSanitizer only in code that it instruments, and a container that the code of Varn and of the engine share runs the code of either, so the C++ of Varn builds with AddressSanitizer too.
haylen_check_dependency_memory(varn-runtime varn-core)

# QUIC carries the WebTransport clients and servers of the platforms that open UDP sockets, through ngtcp2 and its crypto backend on the OpenSSL that Varn builds with TLS, whose API of QUIC the backend needs. Only the static library builds, and its addresses are the generic ones of ngtcp2, since the engine hands it addresses that it reads itself and never a socket of the system. The OpenSSL of Varn builds after the configure, so the checks of its symbols of QUIC take their answers from the options. A build without the TLS of Varn, such as the web, has no QUIC.
# The library clears its secrets on Windows with a function whose header comes only with the socket addresses of the system, so a patch includes that header.
if(VARN_ENABLE_TLS)
  set(ngtcp2_patches "${CMAKE_CURRENT_LIST_DIR}/patches/ngtcp2-secure-clear.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/ngtcp2-openssl-layer.patch")
  set(ngtcp2_hash 47a45831928b84f6829834326820b25ecc5728a4971dd1b0cbd7dd4aed99c4d7)
  haylen_patched_package_key(ngtcp2_cache_key ${ngtcp2_hash} ${ngtcp2_patches})
  CPMAddPackage(
    NAME ngtcp2
    VERSION 1.27.0
    URL "https://github.com/ngtcp2/ngtcp2/releases/download/v1.27.0/ngtcp2-1.27.0.tar.xz"
    URL_HASH SHA256=${ngtcp2_hash}
    PATCHES ${ngtcp2_patches}
    CUSTOM_CACHE_KEY ${ngtcp2_cache_key}
    OPTIONS "ENABLE_LIB_ONLY ON" "BUILD_TESTING OFF" "ENABLE_SHARED_LIB OFF" "ENABLE_STATIC_LIB ON" "ENABLE_OPENSSL ON" "ENABLE_GNUTLS OFF" "ENABLE_BORINGSSL OFF" "ENABLE_PICOTLS OFF" "ENABLE_WOLFSSL OFF"
      "HAVE_SSL_PROVIDE_QUIC_DATA OFF" "HAVE_SSL_SET_QUIC_TLS_CBS ON"
    EXCLUDE_FROM_ALL YES
    SYSTEM YES
  )
  haylen_license(ngtcp2 NAME "ngtcp2" SPDX MIT FILES "${ngtcp2_SOURCE_DIR}/COPYING" TARGETS ngtcp2_static ngtcp2_crypto_ossl_static PACKAGES ngtcp2)
  target_compile_definitions(ngtcp2_static PUBLIC NGTCP2_USE_GENERIC_SOCKADDR NGTCP2_AF_INET=2 NGTCP2_AF_INET6=10)
  haylen_disable_warnings(ngtcp2_static ngtcp2_crypto_ossl_static)
endif()

# The data channels of WebRTC of the platforms without a browser come from libdatachannel, which joins the streams of SCTP of usrsctp and the paths of ICE of libjuice under the DTLS of the OpenSSL that Varn builds, so a build without the TLS of Varn, such as the web, whose browser brings WebRTC, and a port take none of them. The three projects compile into libraries of the engine from their sources, without the media, the WebSockets, the servers and the programs that they also bring, and with nothing of their own checks of the system, since what the headers of each platform hold is known.
# The project of usrsctp publishes no releases, so its latest commit of the fork that libdatachannel builds with is pinned, and plog is the log of libdatachannel, whose headers no source of the engine reaches.
if(VARN_ENABLE_TLS AND NOT HAYLEN_PORT_PLATFORM)
  set(datachannel_patches "${CMAKE_CURRENT_LIST_DIR}/patches/libdatachannel-sctp-lock.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/libdatachannel-stored-calls.patch")
  set(datachannel_hash 319a49bce81255bbac4ee28d1e3a8e12b1466030705319de4a4ed566541dc34a)
  haylen_patched_package_key(datachannel_cache_key ${datachannel_hash} ${datachannel_patches})
  CPMAddPackage(
    NAME libdatachannel
    URL "https://github.com/paullouisageneau/libdatachannel/archive/refs/tags/v0.25.0.tar.gz"
    URL_HASH SHA256=${datachannel_hash}
    PATCHES ${datachannel_patches}
    CUSTOM_CACHE_KEY ${datachannel_cache_key}
    DOWNLOAD_ONLY YES
  )
  haylen_license(libdatachannel NAME "libdatachannel" SPDX MPL-2.0 FILES "${libdatachannel_SOURCE_DIR}/LICENSE" TARGETS haylen-datachannel PACKAGES libdatachannel SOURCE "https://github.com/paullouisageneau/libdatachannel/archive/refs/tags/v0.25.0.tar.gz" PATCHES ${datachannel_patches})
  CPMAddPackage(
    NAME libjuice
    URL "https://github.com/paullouisageneau/libjuice/archive/refs/tags/v1.7.6.tar.gz"
    URL_HASH SHA256=eeff67ebd5c163e219d93dc1957ec0c60bf9d9e3df5fcf4e7560fdd71d4db062
    DOWNLOAD_ONLY YES
  )
  haylen_license(libjuice NAME "libjuice" SPDX MPL-2.0 FILES "${libjuice_SOURCE_DIR}/LICENSE" TARGETS haylen-juice PACKAGES libjuice SOURCE "https://github.com/paullouisageneau/libjuice/archive/refs/tags/v1.7.6.tar.gz")
  set(usrsctp_patches "${CMAKE_CURRENT_LIST_DIR}/patches/usrsctp-iterator-thread.patch")
  set(usrsctp_hash aca2934d38e0b60150e7c76364ab974ffb7e7e69121ea9c3cb625c6c6aee4246)
  haylen_patched_package_key(usrsctp_cache_key ${usrsctp_hash} ${usrsctp_patches})
  CPMAddPackage(
    NAME usrsctp
    URL "https://github.com/paullouisageneau/usrsctp/archive/b80710d09ae9e5921d32fa23d1f9db22fa851c83.tar.gz"
    URL_HASH SHA256=${usrsctp_hash}
    PATCHES ${usrsctp_patches}
    CUSTOM_CACHE_KEY ${usrsctp_cache_key}
    DOWNLOAD_ONLY YES
  )
  haylen_license(usrsctp NAME "usrsctp" SPDX BSD-3-Clause FILES "${usrsctp_SOURCE_DIR}/LICENSE.md" TARGETS haylen-usrsctp PACKAGES usrsctp)
  CPMAddPackage(
    NAME plog
    URL "https://github.com/SergiusTheBest/plog/archive/refs/tags/1.1.11.tar.gz"
    URL_HASH SHA256=d60b8b35f56c7c852b7f00f58cbe9c1c2e9e59566c5b200512d0cdbb6309a7c2
    DOWNLOAD_ONLY YES
  )
  haylen_license(plog NAME "plog" SPDX MIT FILES "${plog_SOURCE_DIR}/LICENSE" TARGETS haylen-datachannel PACKAGES plog)
  find_package(Threads REQUIRED)

  file(GLOB usrsctp_sources "${usrsctp_SOURCE_DIR}/usrsctplib/*.c" "${usrsctp_SOURCE_DIR}/usrsctplib/netinet/*.c" "${usrsctp_SOURCE_DIR}/usrsctplib/netinet6/*.c")
  add_library(haylen-usrsctp STATIC ${usrsctp_sources})
  target_include_directories(haylen-usrsctp SYSTEM PUBLIC "${usrsctp_SOURCE_DIR}/usrsctplib")
  target_compile_definitions(haylen-usrsctp PRIVATE __Userspace__ SCTP_SIMPLE_ALLOCATOR SCTP_PROCESS_LEVEL_LOCKS)
  target_link_libraries(haylen-usrsctp PRIVATE Threads::Threads)

  file(GLOB juice_sources "${libjuice_SOURCE_DIR}/src/*.c")
  add_library(haylen-juice STATIC ${juice_sources})
  target_include_directories(haylen-juice SYSTEM PUBLIC "${libjuice_SOURCE_DIR}/include" PRIVATE "${libjuice_SOURCE_DIR}/src" "${libjuice_SOURCE_DIR}/include/juice")
  target_compile_definitions(haylen-juice PUBLIC JUICE_STATIC PRIVATE USE_NETTLE=0 NO_SERVER)
  target_link_libraries(haylen-juice PRIVATE Threads::Threads)

  file(GLOB datachannel_sources "${libdatachannel_SOURCE_DIR}/src/*.cpp" "${libdatachannel_SOURCE_DIR}/src/impl/*.cpp")
  add_library(haylen-datachannel STATIC ${datachannel_sources})
  target_include_directories(haylen-datachannel SYSTEM PUBLIC "${libdatachannel_SOURCE_DIR}/include" PRIVATE "${libdatachannel_SOURCE_DIR}/include/rtc" "${libdatachannel_SOURCE_DIR}/src" "${plog_SOURCE_DIR}/include")
  target_compile_definitions(haylen-datachannel PUBLIC RTC_STATIC RTC_ENABLE_MEDIA=0 RTC_ENABLE_WEBSOCKET=0 PRIVATE RTC_EXPORTS USE_GNUTLS=0 USE_NICE=0 RTC_SYSTEM_JUICE=0)
  target_link_libraries(haylen-datachannel PRIVATE haylen-juice haylen-usrsctp OpenSSL::SSL OpenSSL::Crypto Threads::Threads)

  # The headers of the system that usrsctp reaches: only the SDK of macOS holds the routes of Apple platforms, whose socket addresses carry their length.
  if(WIN32)
    foreach(target IN ITEMS haylen-juice haylen-datachannel)
      target_compile_definitions(${target} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    endforeach()
    target_link_libraries(haylen-usrsctp PRIVATE ws2_32 iphlpapi)
    target_link_libraries(haylen-juice PRIVATE ws2_32 bcrypt)
    # The atomic functions of a shared pointer that libdatachannel calls are deprecated in C++20, whose headers of MSVC turn that warning on for every source that calls them.
    target_compile_definitions(haylen-datachannel PRIVATE _SILENCE_CXX20_OLD_SHARED_PTR_ATOMIC_SUPPORT_DEPRECATION_WARNING)
    target_link_libraries(haylen-datachannel PRIVATE ws2_32)
  elseif(APPLE)
    target_compile_definitions(haylen-usrsctp PRIVATE HAVE_SYS_QUEUE_H HAVE_NETINET_IP_ICMP_H HAVE_SA_LEN HAVE_SIN_LEN HAVE_SIN6_LEN HAVE_SCONN_LEN __APPLE_USE_RFC_2292)
    if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
      target_compile_definitions(haylen-usrsctp PRIVATE HAVE_NET_ROUTE_H)
    endif()
  else()
    target_compile_definitions(haylen-usrsctp PRIVATE HAVE_SYS_QUEUE_H HAVE_NETINET_IP_ICMP_H HAVE_LINUX_IF_ADDR_H HAVE_LINUX_RTNETLINK_H HAVE_NET_ROUTE_H _GNU_SOURCE)
  endif()

  haylen_disable_warnings(haylen-usrsctp haylen-juice haylen-datachannel)
  haylen_check_dependency_memory(haylen-usrsctp haylen-juice haylen-datachannel)
  set(HAYLEN_DATA_CHANNELS ON)
endif()

# SDL opens the window, runs the frames and reads the input and the controllers of every platform but Android and the platforms of ports, which bring their own platform layer. It builds as a static library with its video, event and gamepad subsystems alone, whose gamepads read their own motion sensors, since the engine plays sound through miniaudio and draws through its own devices, and it rumbles controllers through their gamepads without its haptic subsystem. Linux builds keep X11, Wayland and udev, whose libraries SDL loads when the app starts, and Apple builds keep Metal, which the window hands to the Metal device.
set(haylen_sdl_options
  "SDL_SHARED OFF" "SDL_STATIC ON" "SDL_TEST_LIBRARY OFF" "SDL_TESTS OFF" "SDL_EXAMPLES OFF" "SDL_INSTALL OFF" "SDL_UNINSTALL OFF"
  "SDL_AUDIO OFF" "SDL_GPU OFF" "SDL_RENDER OFF" "SDL_CAMERA OFF" "SDL_SENSOR OFF" "SDL_HAPTIC OFF" "SDL_HIDAPI_LIBUSB OFF" "SDL_POWER OFF" "SDL_DIALOG OFF" "SDL_TRAY OFF"
  "SDL_OFFSCREEN OFF" "SDL_KMSDRM OFF" "SDL_RPI OFF" "SDL_ROCKCHIP OFF" "SDL_VIVANTE OFF" "SDL_LIBURING OFF" "SDL_PIPEWIRE OFF" "SDL_OPENVR OFF"
)
# The tests open windows of the dummy video driver of SDL, which draws nothing and needs no display, so only a tree with the tests builds it, and no SDK or app carries it.
if(HAYLEN_BUILD_TESTS)
  list(APPEND haylen_sdl_options "SDL_DUMMYVIDEO ON")
else()
  list(APPEND haylen_sdl_options "SDL_DUMMYVIDEO OFF")
endif()
# Apple platforms draw through Metal alone, so their SDL carries neither OpenGL nor Vulkan, and UIKit apps read their controllers through GameController, so their SDL reads none.
if(APPLE)
  list(APPEND haylen_sdl_options "SDL_OPENGL OFF" "SDL_OPENGLES OFF" "SDL_VULKAN OFF")
endif()
if(HAYLEN_PLATFORM MATCHES "^(ios|tvos)$")
  list(APPEND haylen_sdl_options "SDL_JOYSTICK OFF" "SDL_HIDAPI OFF")
endif()
# SDL reads the keys of keyboards on iOS, iPadOS, Mac Catalyst, tvOS and visionOS through GameController, which sees only the keyboards of the hardware, and the arrows and escape of a keyboard as key commands too, so the patch takes every key from the presses of UIKit, which carry the keys of every source, such as Full Keyboard Access, Voice Control, Switch Control, remote control and UI tests, and turns the presses of remotes and game controllers into keys whether a keyboard is connected or not. It also drops the swipes of the Apple TV remote that SDL turns into arrows, since the engine reads the touch surface of the remote as its stick.
# SDL hides, shows and styles the status bar through UIApplication, which does nothing while view controllers decide the status bar and which iOS 27 reports as a misuse at every call, so the next patch leaves the status bar to the view controllers.
# SDL covers a UIKit scene with a launch window of its own and opens the window of the app only after the scene connected, which shows a black frame as that window takes over, so the next patch starts the app while the scene connects, without the launch window.
# SDL reads mice on tvOS only when the Info.plist has the key UIApplicationSupportsIndirectInputEvents, which only iOS and iPadOS define, and logs at every launch that it is missing, so the next patch reads them on tvOS without it.
# SDL reads the buttons and the wheel of every mouse that GameController knows through GameController alone, which sees only the mice of the hardware, so the next patch takes the buttons of a pointer that the scene does not lock from UIKit, which reports the clicks of every source, and leaves GameController the buttons and the wheel of a locked pointer.
# SDL paces the main callbacks of UIKit by a display link at the highest rate of the display, whatever rate the app asks for, so the next patch makes that display link follow the hint of the callback rate.
# SDL reads the keys of the whole page on the web, so a page that hosts the app next to elements of its own, such as an editor, could keep their keys from the app only by stopping them before they reach those elements, so the next patch skips the keys that the runtime marks.
# SDL writes a CSS size of one pixel on a canvas whose window closes at a pixel density other than 1, also on a canvas that the page sizes itself, so the next window on it takes the size of `haylen.json` and never follows the page, and the next patch leaves the style of such a canvas to the page.
# The Direct3D devices compose transparent windows of Windows through DirectComposition, whose visual the redirection surface of the window covers, so the next patch creates such windows without one.
# Windows merges the autorepeats of a held key that the app has not read yet into one message that counts them, which SDL sent as one key and one character, so the next patch sends one for every repeat.
# SDL drops the copy of a click that X11 reports from both a device and the virtual pointer by the state of the buttons, which a quick click has already left, so the next patch drops the copy with the same source, button and time.
# SDL waits for an input method of X11 that is not there yet with the locale modifiers of the program instead of those of the user, by which Xlib never finds it, gives its context no focus when the window already has it, and ends the app at a message to an input method that just ended, so the next patch waits with those of the user, hands over the focus and lets the app go on.
# SDL drops the motion of a pointer that comes back to an X11 window from a child window of it, such as a web view, so the next patch sends it.
# SDL talks to IBus and Fcitx through XIM on X11, whose waits have no bound, so the next patch takes its D-Bus client there too and lets nothing in it wait.
# SDL names a Wayland display after the description or the model of its monitor, which two monitors of one model share, and keeps the name of its output, such as `DP-1`, to itself, so the next patch publishes that name as a property of the display.
# SDL keeps to itself the seat and the serial of the press of a mouse button on a Wayland window, which a compositor needs to move the window with that press, so the next patch publishes them as properties of the window while the left button stays down.
# SDL stamps the pointer events of a web canvas with the moment it reads them and drops the samples that the browser coalesced into a move, so the next patch stamps them with the time stamps of the page and hands SDL every sample.
# SDL takes every drop on a web canvas and copies its files into the memory of the page, also while the app turns the events of drops off, and ends the drop before it read the files, so the last patch leaves the drops to the page while those events are off.
if(NOT ANDROID AND NOT HAYLEN_PORT_PLATFORM)
  set(sdl_patches "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-uikit-presses.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-uikit-status-bar.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-uikit-scene-launch.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-uikit-tvos-mouse.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-uikit-pointer.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-uikit-wait-event.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-web-page-keys.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-web-canvas-style.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-windows-composition.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-windows-key-repeats.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-windows-click-place.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-x11-quick-clicks.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-x11-late-input-method.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-x11-child-windows.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-x11-dbus-input-method.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-wayland-output-names.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-wayland-press-serial.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-web-pointer-times.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-web-drops.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/sdl-web-quit.patch")
  set(sdl_hash f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f)
  haylen_patched_package_key(sdl_cache_key ${sdl_hash} ${sdl_patches})
  # SDL picks its UIKit backend by the system name, which Mac Catalyst builds name Darwin for the macOS SDK they compile against, so SDL configures with the name of iOS there.
  if(HAYLEN_CATALYST)
    set(CMAKE_SYSTEM_NAME iOS)
  endif()
  CPMAddPackage(
    NAME SDL3
    VERSION 3.4.20
    URL "https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz"
    URL_HASH SHA256=${sdl_hash}
    PATCHES ${sdl_patches}
    CUSTOM_CACHE_KEY ${sdl_cache_key}
    OPTIONS ${haylen_sdl_options}
    EXCLUDE_FROM_ALL YES
    SYSTEM YES
  )
  if(HAYLEN_CATALYST)
    set(CMAKE_SYSTEM_NAME Darwin)
  endif()
  haylen_license(sdl NAME "SDL" SPDX "Zlib AND BSD-3-Clause" FILES "${SDL3_SOURCE_DIR}/LICENSE.txt" "${SDL3_SOURCE_DIR}/src/hidapi/LICENSE-bsd.txt" "${SDL3_SOURCE_DIR}/src/video/yuv2rgb/LICENSE" TARGETS SDL3-static SDL3_Headers PACKAGES SDL3)
  haylen_disable_warnings(SDL3-static)

  # SDL compiles every source with a precompiled header of its own, which holds its build configuration. A compiler cache refuses every compile of MSVC that uses or makes one, and with GCC it finds an object by a hash that leaves the configuration in the header out, so an object built with other options of SDL would come back. So SDL builds without it, and the hash of each of its sources covers every header and option.
  set_property(TARGET SDL3-static PROPERTY DISABLE_PRECOMPILE_HEADERS ON)

  # SDL links its frameworks through the framework feature of `LINK_LIBRARY`, whose name CMake drops from the link line while it keeps the flag when another library links the same framework with a plain flag first, such as Foundation through Varn, so SDL links them with plain flags as the other libraries do.
  if(APPLE)
    foreach(property IN ITEMS LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
      get_target_property(sdl_links SDL3-static ${property})
      string(REGEX REPLACE "\\$<LINK_LIBRARY:FRAMEWORK,([A-Za-z]+)>" "-framework \\1" sdl_links "${sdl_links}")
      string(REGEX REPLACE "\\$<LINK_LIBRARY:WEAK_FRAMEWORK,([A-Za-z]+)>" "-weak_framework \\1" sdl_links "${sdl_links}")
      set_property(TARGET SDL3-static PROPERTY ${property} "${sdl_links}")
    endforeach()
    # Apple platforms keep the threads of POSIX in the system library that every program links, and libuv names it again for Varn, so the link option of SDL that names it a third time goes, since the linker warns about the duplicate.
    get_target_property(sdl_options SDL3-static INTERFACE_LINK_OPTIONS)
    list(REMOVE_ITEM sdl_options "-lpthread")
    set_property(TARGET SDL3-static PROPERTY INTERFACE_LINK_OPTIONS "${sdl_options}")
  endif()
endif()

# The list of controllers that the players of many apps mapped. SDL leaves the buttons of a controller without a mapping unread, and Android reports the ones that it does not know in other places, so the desktops embed the lines of their own system and Android its own, which the tests of the hosts read too. The systems of Apple phones and televisions and the browsers map their controllers themselves.
set(haylen_gamepad_system_windows "Windows")
set(haylen_gamepad_system_linux "Linux")
set(haylen_gamepad_system_macos "Mac OS X")
if(ANDROID OR DEFINED haylen_gamepad_system_${HAYLEN_PLATFORM})
  CPMAddPackage(
    NAME gamepad_mappings
    URL "https://github.com/mdqinc/SDL_GameControllerDB/archive/ad9777100860e892d4970b7061e0efddd08f9f8a.tar.gz"
    URL_HASH SHA256=0357b7f1c80406c9f46ad581b54e4c44daf8664864c871ae94fc134c870f2a40
    DOWNLOAD_ONLY YES
  )
  haylen_license(gamepad-mappings NAME "SDL_GameControllerDB" SPDX Zlib FILES "${gamepad_mappings_SOURCE_DIR}/LICENSE" TARGETS haylen-runtime PACKAGES gamepad_mappings)
  function(haylen_gamepad_lines start system file)
    file(STRINGS "${gamepad_mappings_SOURCE_DIR}/gamecontrollerdb.txt" lines REGEX "^${start}.*platform:${system},$" ENCODING UTF-8)
    list(JOIN lines "\n" lines)
    file(CONFIGURE OUTPUT "${file}" CONTENT "${lines}\n" @ONLY NEWLINE_STYLE UNIX)
  endfunction()
  set(HAYLEN_ANDROID_GAMEPAD_MAPPINGS "${CMAKE_CURRENT_BINARY_DIR}/generated/android-gamepad-mappings.txt")
  haylen_gamepad_lines("05000000" "Android" "${HAYLEN_ANDROID_GAMEPAD_MAPPINGS}")
  if(NOT ANDROID)
    set(HAYLEN_GAMEPAD_MAPPINGS "${CMAKE_CURRENT_BINARY_DIR}/generated/gamepad-mappings.txt")
    haylen_gamepad_lines("" "${haylen_gamepad_system_${HAYLEN_PLATFORM}}" "${HAYLEN_GAMEPAD_MAPPINGS}")
  endif()
endif()

# GameActivity of the AndroidX games libraries hosts Android apps. The engine port `android` of the tooling builds the player outside Gradle, so the engine links the static library of its native side from the prefab folder of the AAR, whose Java classes the Android library and template use at the same version.
if(ANDROID)
  CPMAddPackage(
    NAME games_activity
    VERSION 4.4.2
    URL "https://dl.google.com/android/maven2/androidx/games/games-activity/4.4.2/games-activity-4.4.2.aar"
    URL_HASH SHA256=16069bb61a34e9cc7a4f6b4cef0ddb9e2f3f61fe781b282787f574f8880ba38e
    DOWNLOAD_ONLY YES
  )

  # The Android Frame Pacing library presents the frames at the pace of the display. The engine links its static library from the prefab folder of the AAR, which holds the few classes of Java that it needs inside itself.
  CPMAddPackage(
    NAME games_frame_pacing
    VERSION 2.1.3
    URL "https://dl.google.com/android/maven2/androidx/games/games-frame-pacing/2.1.3/games-frame-pacing-2.1.3.aar"
    URL_HASH SHA256=a9f83e0cf47d694ed2cea0ae995d5cf7411060d9d4b680610430d03d6b20ea27
    DOWNLOAD_ONLY YES
  )
endif()

# The OpenXR loader of Khronos finds the XR runtime of the system on Windows, Linux and Android, such as the one of a headset that a computer drives or the one of a standalone headset, and the engine links it as a static library without its API layers, tests and samples, with the JSON reader that it bundles, so an app carries the loader in its own binary.
# On Android the loader links the libraries of the system by the names that the options give it, since the paths it would find are those of the NDK of this machine, which the SDK would carry to every other one.
if(HAYLEN_OPENXR)
  CPMAddPackage(
    NAME OpenXR
    VERSION 1.1.65
    URL "https://github.com/KhronosGroup/OpenXR-SDK/archive/refs/tags/release-1.1.65.tar.gz"
    URL_HASH SHA256=27aa797baf680c5f836b6138e78e59e2f72d6becfef6d4587ed9a57756d6d3b3
    OPTIONS "BUILD_LOADER ON" "DYNAMIC_LOADER OFF" "BUILD_API_LAYERS OFF" "BUILD_TESTS OFF" "BUILD_CONFORMANCE_TESTS OFF" "BUILD_SDK_TESTS OFF" "BUILD_WITH_SYSTEM_JSONCPP OFF" "ANDROID_LIBRARY android" "ANDROID_LOG_LIBRARY log"
    EXCLUDE_FROM_ALL YES
    SYSTEM YES
  )
  haylen_license(openxr NAME "OpenXR Loader" SPDX "Apache-2.0 AND MIT" FILES "${OpenXR_SOURCE_DIR}/LICENSE" "${OpenXR_SOURCE_DIR}/src/external/jsoncpp/LICENSE" TARGETS openxr_loader headers PACKAGES OpenXR)
  haylen_disable_warnings(openxr_loader)
endif()

# Opus decodes the Ogg Opus sounds of the plugin `haylen.audio.opus`. Its latest version is a tag of its repository.
CPMAddPackage(
  NAME opus
  URL "https://github.com/xiph/opus/archive/refs/tags/v1.6.1.tar.gz"
  URL_HASH SHA256=bf0b97ec7a65890b8db90ef94c4d6c18de12584c3085031953a10986f5917745
  DOWNLOAD_ONLY YES
)
haylen_license(opus NAME "Opus" SPDX BSD-3-Clause FILES "${opus_SOURCE_DIR}/COPYING" TARGETS haylen-opus PACKAGES opus)

CPMAddPackage(
  NAME stb
  URL "https://github.com/nothings/stb/archive/d14d46f6b44456eb88beac58cba833a4135d4c89.tar.gz"
  URL_HASH SHA256=1b59a668a789a28a8fd4e01ff1413eec7eaeb28688bafdc66ec7068f4e7095e1
  DOWNLOAD_ONLY YES
)
haylen_license(stb NAME "stb" SPDX "MIT OR Unlicense" FILES "${stb_SOURCE_DIR}/LICENSE" TARGETS haylen-stb haylen-stb-vorbis PACKAGES stb)

# NanoSVG reads SVG documents into cubic curves and rasterizes them with anti-aliasing, which vector images rasterize their sizes with. It publishes no releases, so it is pinned to a commit of its default branch.
# NanoSVG hides the shapes of `display` none but draws those whose `visibility` is hidden, such as the background a drawing program leaves in a logo, so a patch hides those too.
# NanoSVG reads the unitless coordinates of a gradient in the bounding box of its shape, the default units of SVG, as lengths of the document, which collapses the gradient, so a patch reads them as fractions of the box, which it stretches over the shape after the gradient transform.
set(nanosvg_patches "${CMAKE_CURRENT_LIST_DIR}/patches/nanosvg-visibility.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/nanosvg-bounding-box-gradients.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/nanosvg-style-bounds.patch")
set(nanosvg_hash 2bc68bdb518d7800252042e5cad50a0ab321596f0cbf49ef2a752926329063d2)
haylen_patched_package_key(nanosvg_cache_key ${nanosvg_hash} ${nanosvg_patches})
CPMAddPackage(
  NAME nanosvg
  URL "https://github.com/memononen/nanosvg/archive/239e102ec2c691f2902e20ace2ed36ee4a35cfe6.tar.gz"
  URL_HASH SHA256=${nanosvg_hash}
  PATCHES ${nanosvg_patches}
  CUSTOM_CACHE_KEY ${nanosvg_cache_key}
  DOWNLOAD_ONLY YES
)
haylen_license(nanosvg NAME "NanoSVG" SPDX Zlib FILES "${nanosvg_SOURCE_DIR}/LICENSE.txt" TARGETS haylen-nanosvg PACKAGES nanosvg)

# msdfgen measures how far a point lies from the edges of the outline of a glyph, the cubic curves of OpenType CFF fonts included.
CPMAddPackage(
  NAME msdfgen
  URL "https://github.com/Chlumsky/msdfgen/archive/refs/tags/v1.13.tar.gz"
  URL_HASH SHA256=93cd1ad8918c1a78c5c96e82d4f4c77f0eb86c2e7e8579a0967e54196c4b7167
  DOWNLOAD_ONLY YES
)
haylen_license(msdfgen NAME "msdfgen" SPDX MIT FILES "${msdfgen_SOURCE_DIR}/LICENSE.txt" TARGETS haylen-msdfgen PACKAGES msdfgen)

# HarfBuzz shapes text with the OpenType tables of its font: ligatures, contextual forms, mark positioning and kerning.
# HarfBuzz writes to memory that every thread shares whenever its rasterizer adds an edge, while the engine rasterizes glyphs on several workers, so a patch compares the address of that memory without writing to it.
set(harfbuzz_patches "${CMAKE_CURRENT_LIST_DIR}/patches/harfbuzz-shared-pool.patch")
set(harfbuzz_hash 968536e9abd782f07f7954044c0c4020199fcdd39b41d221ec42d2a3be4a44df)
haylen_patched_package_key(harfbuzz_cache_key ${harfbuzz_hash} ${harfbuzz_patches})
CPMAddPackage(
  NAME harfbuzz
  URL "https://github.com/harfbuzz/harfbuzz/releases/download/15.0.0/harfbuzz-15.0.0.tar.xz"
  URL_HASH SHA256=${harfbuzz_hash}
  PATCHES ${harfbuzz_patches}
  CUSTOM_CACHE_KEY ${harfbuzz_cache_key}
  DOWNLOAD_ONLY YES
)
haylen_license(harfbuzz NAME "HarfBuzz" SPDX MIT-Modern-Variant FILES "${harfbuzz_SOURCE_DIR}/COPYING" TARGETS haylen-harfbuzz PACKAGES harfbuzz)

# SheenBidi resolves the bidirectional levels and the visual order of paragraphs and finds their script runs.
CPMAddPackage(
  NAME sheenbidi
  URL "https://github.com/Tehreer/SheenBidi/archive/refs/tags/v3.0.0.tar.gz"
  URL_HASH SHA256=86c56014034739ba39a24c23eb00323b0bf6f737354f665786015fca842af786
  DOWNLOAD_ONLY YES
)
haylen_license(sheenbidi NAME "SheenBidi" SPDX Apache-2.0 FILES "${sheenbidi_SOURCE_DIR}/LICENSE" TARGETS haylen-sheenbidi PACKAGES sheenbidi)

# The libunibreak library finds the line break opportunities and the grapheme clusters of Unicode text.
CPMAddPackage(
  NAME libunibreak
  URL "https://github.com/adah1972/libunibreak/releases/download/libunibreak_8_0/libunibreak-8.0.tar.gz"
  URL_HASH SHA256=9c4fad6e517338a098373acc9f35579ae2c325e6446666fb9ac2666ba15ceba4
  DOWNLOAD_ONLY YES
)
haylen_license(libunibreak NAME "libunibreak" SPDX Zlib FILES "${libunibreak_SOURCE_DIR}/LICENCE" TARGETS haylen-unibreak PACKAGES libunibreak)

# PCRE2 runs the regular expressions of the searches of text, with the Unicode properties and bounds on the work of each match.
CPMAddPackage(
  NAME pcre2
  URL "https://github.com/PCRE2Project/pcre2/releases/download/pcre2-10.50/pcre2-10.50.tar.gz"
  URL_HASH SHA256=6b82c13aec938cc8187e31d067277160ebd2262524c3ecd2dbf392511d623e4d
  DOWNLOAD_ONLY YES
)
haylen_license(pcre2 NAME "PCRE2" SPDX "BSD-3-Clause WITH PCRE2-exception" FILES "${pcre2_SOURCE_DIR}/LICENCE.md" TARGETS haylen-pcre2 _BUNDLED_PCRE2 PACKAGES pcre2)

# The Thai model of BudouX finds where Thai text, which has no spaces between words, may break into lines.
CPMAddPackage(
  NAME budoux
  URL "https://github.com/google/budoux/archive/refs/tags/v0.10.2.tar.gz"
  URL_HASH SHA256=4f652e7f1ea1d8b3850743ad1a8aa4866fcbb6ce7c9b7c34a86cc8d548b34a86
  DOWNLOAD_ONLY YES
)
haylen_license(budoux NAME "BudouX" SPDX Apache-2.0 FILES "${budoux_SOURCE_DIR}/LICENSE" TARGETS haylen-engine PACKAGES budoux)
# The libraries of AndroidX and Kotlin that the Android libraries of the engine bring hold no license file, so their license comes from BudouX, whose file holds the text of that license alone.
if(ANDROID)
  haylen_license(androidx NAME "AndroidX" SPDX Apache-2.0 FILES "${budoux_SOURCE_DIR}/LICENSE" TARGETS haylen-runtime haylen-game-activity haylen-frame-pacing PACKAGES games_activity games_frame_pacing)
  haylen_license(kotlin NAME "Kotlin" SPDX Apache-2.0 FILES "${budoux_SOURCE_DIR}/LICENSE" TARGETS haylen-runtime)
elseif(EMSCRIPTEN)
  # The programs of the web carry the runtime and the C library of Emscripten.
  haylen_license(emscripten NAME "Emscripten" SPDX "MIT OR NCSA" FILES "${EMSCRIPTEN_ROOT_PATH}/LICENSE" TARGETS haylen-runtime)
  haylen_license(musl NAME "musl" SPDX MIT FILES "${EMSCRIPTEN_ROOT_PATH}/system/lib/libc/musl/COPYRIGHT" TARGETS haylen-runtime)
endif()

# Parses floating point numbers the way `std::from_chars` does, which the C++ library of Apple platforms offers only from iOS and tvOS 26 and macOS 26.
CPMAddPackage(
  NAME fast_float
  URL "https://github.com/fastfloat/fast_float/archive/refs/tags/v8.3.3.tar.gz"
  URL_HASH SHA256=4dd695f051893c8218faf2ed9871fa4a4990aa6aee2d3190ed7bfa2e83092245
  DOWNLOAD_ONLY YES
)
haylen_license(fast-float NAME "fast_float" SPDX MIT FILES "${fast_float_SOURCE_DIR}/LICENSE-MIT" TARGETS haylen-fast-float PACKAGES fast_float)

# The Vorbis decoder that miniaudio vendors takes the residue of any number of channels coded together as that of two, which cuts it short and breaks every sound of more than two channels, so a patch counts the channels. It also takes the memory of the partitions of that residue from the stack, whatever a file asks for, so another patch takes it from the heap. A third patch keeps the counts of a damaged file from writing past the memory that they asked for.
set(miniaudio_patches "${CMAKE_CURRENT_LIST_DIR}/patches/miniaudio-surround-vorbis.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/miniaudio-vorbis-partition-memory.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/miniaudio-vorbis-damaged-files.patch")
set(miniaudio_hash 838ba55a21c9142adf7b76bdc4351e5cd8b7ae128f46b25ec25f94ae9969c600)
haylen_patched_package_key(miniaudio_cache_key ${miniaudio_hash} ${miniaudio_patches})
CPMAddPackage(
  NAME miniaudio
  URL "https://github.com/mackron/miniaudio/archive/refs/tags/0.11.26.tar.gz"
  URL_HASH SHA256=${miniaudio_hash}
  PATCHES ${miniaudio_patches}
  CUSTOM_CACHE_KEY ${miniaudio_cache_key}
  DOWNLOAD_ONLY YES
)
haylen_license(miniaudio NAME "miniaudio" SPDX "Unlicense OR MIT-0" FILES "${miniaudio_SOURCE_DIR}/LICENSE" TARGETS haylen-miniaudio PACKAGES miniaudio)

# Box2D recycles the contacts of shapes that barely moved with the material they had, so a patch makes a new material of a shape reach its contacts in the next step, another one finds the points that lie on a diagonal of a polygon inside it, a third one lets the pre-solve callback change the friction and restitution of a contact and makes the pre-solve flag of a shape and the recycling flag of a body reach the contacts they have, two write the snapshot of a world into the memory of the caller and read it back into the memory that the world already holds, keeping the largest size it reached, one keeps the motor of a joint within the limits of the joint, and the last one lets a joint go and hold again.
set(box2d_patches "${CMAKE_CURRENT_LIST_DIR}/patches/box2d-material-contacts.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/box2d-point-in-polygon.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/box2d-contact-listeners.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/box2d-snapshot-in-place.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/box2d-snapshot-restore-in-place.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/box2d-joint-limits.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/box2d-joint-enabled.patch")
set(box2d_hash ffec747b27a2267016f8d0240d658c82d187fb2271fa0f69fcbe53fbc067180d)
haylen_patched_package_key(box2d_cache_key ${box2d_hash} ${box2d_patches})
CPMAddPackage(
  NAME box2d
  URL "https://github.com/erincatto/box2d/archive/refs/tags/v3.2.0.tar.gz"
  URL_HASH SHA256=${box2d_hash}
  PATCHES ${box2d_patches}
  CUSTOM_CACHE_KEY ${box2d_cache_key}
  SYSTEM YES
)
haylen_license(box2d NAME "Box2D" SPDX MIT FILES "${box2d_SOURCE_DIR}/LICENSE" TARGETS box2d PACKAGES box2d)
haylen_disable_warnings(box2d)

# Jolt Physics simulates the 3D worlds in single precision. The worlds run its jobs on the job system of the engine and its memory through the allocator of the engine, so its own job system, profiler, object streams and GPU compute stay out, and its debug renderer builds into every configuration, since the debug drawing `physics3d` draws through it in every build while the drawing is on.
# Jolt picks its SIMD instructions when it compiles, so x64 builds take SSE4.2 and POPCNT, which every x64 processor of the platforms of the engine runs, the web takes the SIMD of WebAssembly, and ARM takes Neon where it has it. A patch makes the instructions follow the architecture of the target instead of the generator and the machine that builds, another one finds the sanitizers of GCC whatever a source included before Jolt, a third one makes the broad phase rebuild its trees in buffers it made once, so a step allocates nothing, a fourth one reads the impulses that the solver applied at the points of a contact, which the contact events report, a fifth one keeps the list of the active soft bodies and the lists of the bodies that each soft body collides with from one step to the next, so a step of soft bodies allocates nothing, a sixth one lets the drag of water carry a body at rest along the flow, a seventh one makes the anti-roll bars of vehicles push with the stiffness they name, an eighth one reads and moves the fixed points of a pulley, which move with the origin of a world, a ninth one moves the point where a wheel met the ground the same way, a tenth one lets the limits of a hinge or a slider leave out the place where the joint was made in debug builds too, an eleventh one turns a small body by its own inertia, a twelfth one takes back the mark of a body whose cached contacts no longer hold, which a restored state of a world needs, and a thirteenth one lets a braked wheel or track roll with the ground until its brake holds it with more than it can push.
set(jolt_patches "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-x86-instructions.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-sanitizer-detection.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-quadtree-buffers.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-applied-impulses.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-soft-body-step-buffers.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-buoyancy-drag.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-anti-roll-bar-impulse.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-pulley-fixed-points.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-wheel-contact-position.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-joint-limits.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-small-inertia.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-contact-cache-validation.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/jolt-rolling-brakes.patch")
set(jolt_hash 9a0a405f2375dc4bd9f72486c56e1cbc7794c6a62e42fc48fadea45dfc93dacc)
haylen_patched_package_key(jolt_cache_key ${jolt_hash} ${jolt_patches})
CPMAddPackage(
  NAME jolt
  URL "https://github.com/jrouwe/JoltPhysics/archive/refs/tags/v5.7.0.tar.gz"
  URL_HASH SHA256=${jolt_hash}
  PATCHES ${jolt_patches}
  CUSTOM_CACHE_KEY ${jolt_cache_key}
  SOURCE_SUBDIR Build
  OPTIONS
    "DOUBLE_PRECISION OFF"
    "CROSS_PLATFORM_DETERMINISTIC ON"
    "OBJECT_LAYER_BITS 32"
    "USE_SSE4_1 ON"
    "USE_SSE4_2 ON"
    "USE_AVX OFF"
    "USE_AVX2 OFF"
    "USE_AVX512 OFF"
    "USE_LZCNT OFF"
    "USE_TZCNT OFF"
    "USE_F16C OFF"
    "USE_FMADD OFF"
    "USE_WASM_SIMD ON"
    "JPH_USE_WASM64 OFF"
    "CPP_RTTI_ENABLED ON"
    "CPP_EXCEPTIONS_ENABLED OFF"
    "FLOATING_POINT_EXCEPTIONS_ENABLED OFF"
    "USE_ASSERTS OFF"
    "GENERATE_DEBUG_SYMBOLS OFF"
    "OVERRIDE_CXX_FLAGS OFF"
    "INTERPROCEDURAL_OPTIMIZATION ${HAYLEN_LINK_TIME_OPTIMIZATION}"
    "USE_STATIC_MSVC_RUNTIME_LIBRARY OFF"
    "JPH_BUILD_SHARED_LIBS OFF"
    "ENABLE_ALL_WARNINGS OFF"
    "ENABLE_INSTALL OFF"
    "ENABLE_OBJECT_STREAM OFF"
    "PROFILER_IN_DEBUG_AND_RELEASE OFF"
    "PROFILER_IN_DISTRIBUTION OFF"
    "DEBUG_RENDERER_IN_DEBUG_AND_RELEASE OFF"
    "DEBUG_RENDERER_IN_DISTRIBUTION ON"
    "JPH_USE_DX12 OFF"
    "JPH_USE_VK OFF"
    "JPH_USE_MTL OFF"
    "JPH_USE_CPU_COMPUTE OFF"
  EXCLUDE_FROM_ALL YES
  SYSTEM YES
)
haylen_license(jolt NAME "Jolt Physics" SPDX MIT FILES "${jolt_SOURCE_DIR}/LICENSE" TARGETS Jolt PACKAGES jolt)
haylen_disable_warnings(Jolt)
# A precompiled header keeps the objects of Jolt out of compiler caches, so its sources compile on their own.
set_property(TARGET Jolt PROPERTY DISABLE_PRECOMPILE_HEADERS ON)

# Clipper2 computes the polygon booleans, offsets and constrained triangulations of `math::Polygon2D`. Its core header uses `std::back_inserter` without the header `iterator` that declares it, which the standard library of Emscripten does not bring in through another header, so a patch includes it. Another patch keeps a hole that touches the outline around it at a point, which the repair of rounding errors otherwise drops.
set(clipper2_patches "${CMAKE_CURRENT_LIST_DIR}/patches/clipper2-iterator.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/clipper2-touching-holes.patch")
set(clipper2_hash 2a3693aceab4aed3e39b743e038d87701acc53cf05ed7b2013aab3e0aec5287e)
haylen_patched_package_key(clipper2_cache_key ${clipper2_hash} ${clipper2_patches})
CPMAddPackage(
  NAME clipper2
  URL "https://github.com/AngusJohnson/Clipper2/archive/refs/tags/Clipper2_2.0.1.tar.gz"
  URL_HASH SHA256=${clipper2_hash}
  PATCHES ${clipper2_patches}
  CUSTOM_CACHE_KEY ${clipper2_cache_key}
  SOURCE_SUBDIR CPP
  OPTIONS "CLIPPER2_UTILS OFF" "CLIPPER2_EXAMPLES OFF" "CLIPPER2_TESTS OFF" "CLIPPER2_USINGZ OFF"
  SYSTEM YES
)
haylen_license(clipper2 NAME "Clipper2" SPDX BSL-1.0 FILES "${clipper2_SOURCE_DIR}/LICENSE" TARGETS Clipper2 PACKAGES clipper2)
haylen_disable_warnings(Clipper2)
# Clipper2 links the math library by name, which Apple platforms keep in libSystem, and libuv links it too, so the Apple linker warns about the duplicate.
if(APPLE)
  set_property(TARGET Clipper2 PROPERTY INTERFACE_LINK_LIBRARIES "")
endif()

# MikkTSpace computes the tangents of 3D meshes in the convention that normal maps are baked in. It publishes no releases, so it is pinned to a commit of its default branch.
CPMAddPackage(
  NAME mikktspace
  URL "https://github.com/mmikk/MikkTSpace/archive/3e895b49d05ea07e4c2133156cfa94369e19e409.tar.gz"
  URL_HASH SHA256=aeba65ddee85a679133d510d71d00b108f603752f90b15b9ecf7777033f6e351
  DOWNLOAD_ONLY YES
)
haylen_license(mikktspace NAME "MikkTSpace" SPDX Zlib SECTION "${mikktspace_SOURCE_DIR}/mikktspace.h" "Copyright (C) 2011" "This notice may not be removed or altered from any source distribution." TARGETS haylen-mikktspace PACKAGES mikktspace)

# The library `meshoptimizer` simplifies the meshes of 3D into levels of detail, orders their triangles and vertices for the GPU and splits them into meshlets for `graphics3d::MeshTools3D`, and decodes the buffer views of glTF files that the extensions `EXT_meshopt_compression` and `KHR_meshopt_compression` compress for `gltf::GltfReader3D`.
CPMAddPackage(
  NAME meshoptimizer
  URL "https://github.com/zeux/meshoptimizer/archive/refs/tags/v1.3.tar.gz"
  URL_HASH SHA256=ca4f47d451201593904b9e3067fa54b65db94bc34ab5173864950862b748a145
  DOWNLOAD_ONLY YES
)
haylen_license(meshoptimizer NAME "meshoptimizer" SPDX MIT FILES "${meshoptimizer_SOURCE_DIR}/LICENSE.md" TARGETS haylen-meshoptimizer PACKAGES meshoptimizer)

# The decoder of Draco decodes the meshes of glTF files that the extension `KHR_draco_mesh_compression` compresses, for `gltf::GltfReader3D`, and its encoder writes them for the plugin `haylen.gltf.draco`. The engine compiles only the sources of meshes, with the features of the default build of Draco, and only an app that adds the plugin carries the encoder.
CPMAddPackage(
  NAME draco
  URL "https://github.com/google/draco/archive/refs/tags/1.5.9.tar.gz"
  URL_HASH SHA256=5b84e0e212ccc7b03ace681760a65a66fe2481a5f54df65154cfc8f0cbb87148
  DOWNLOAD_ONLY YES
)
haylen_license(draco NAME "Draco" SPDX Apache-2.0 FILES "${draco_SOURCE_DIR}/LICENSE" TARGETS haylen-draco-decoder haylen-draco-encoder PACKAGES draco)

# Manifold joins, cuts and intersects the closed meshes of 3D for the plugin `haylen.procedural3d.manifold`, which only an app that adds it carries. Its project also brings bindings of other languages, so its sources compile in a library of the engine.
CPMAddPackage(
  NAME manifold
  URL "https://github.com/elalish/manifold/archive/refs/tags/v4.0.0.tar.gz"
  URL_HASH SHA256=9de660d74004d2fd0ee13f5c05638069130e3ca9afc4ef75d2089283788ab13e
  DOWNLOAD_ONLY YES
)
haylen_license(manifold NAME "Manifold" SPDX Apache-2.0 FILES "${manifold_SOURCE_DIR}/LICENSE" TARGETS haylen-manifold PACKAGES manifold)

# The library `xatlas` unwraps the meshes of 3D into the charts of lightmaps for `graphics3d::MeshTools3D`. It publishes no releases, so it is pinned to a commit of its default branch. Its source calls `realloc` and `qsort` without the header `stdlib.h` that declares them, which the standard library of Emscripten does not bring in through another header, so a patch includes it. A second patch works out its angles without the cosines, sines and arc functions of the C library, whose last bits differ from one system to another, and tells its `qsort` apart what is in order from what is equal, so a mesh takes the same charts on every machine.
set(xatlas_patches "${CMAKE_CURRENT_LIST_DIR}/patches/xatlas-standard-library.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/xatlas-same-charts.patch")
set(xatlas_hash 57b56dbedab3bf0a487e4c0ed3cc3fe79210d4a008d59a8326af59196a3487eb)
haylen_patched_package_key(xatlas_cache_key ${xatlas_hash} ${xatlas_patches})
CPMAddPackage(
  NAME xatlas
  URL "https://github.com/jpcy/xatlas/archive/f700c7790aaa030e794b52ba7791a05c085faf0c.tar.gz"
  URL_HASH SHA256=${xatlas_hash}
  PATCHES ${xatlas_patches}
  CUSTOM_CACHE_KEY ${xatlas_cache_key}
  DOWNLOAD_ONLY YES
)
haylen_license(xatlas NAME "xatlas" SPDX MIT FILES "${xatlas_SOURCE_DIR}/LICENSE" TARGETS haylen-xatlas PACKAGES xatlas)

# Recast bakes the navigation meshes of 3D from triangles, and Detour holds them with their tiles, answers their queries and gives the crowds of `navigation3d` their corridors, boundaries, avoidance and path requests. Its project asks for a version of CMake that CMake 4 no longer takes, so its four libraries compile from the sources in a library of the engine. The path search of Detour takes a straight shortcut past a polygon whenever a ray finds one clear, even through areas that cost more than the way around, so a patch takes the shortcut only when it costs less. The tile cache counts the edges around a vertex it removes in a buffer a third of their size, fills the hole of the vertex even when it has fewer than three corners, from numbers nothing wrote, and lays the corners of the hole out four numbers apart in a buffer of three for each, so a second patch gives the buffers room, gives up the removal past them and leaves a hole without area unfilled. A third patch takes the cosines and sines of the avoidance and of the walkable slope from the engine, whose math is the same on every platform.
set(recastnavigation_patches "${CMAKE_CURRENT_LIST_DIR}/patches/detour-any-angle-costs.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/detour-tile-cache-vertex-removal.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/recast-own-angles.patch")
set(recastnavigation_hash d48ca0121962fa0639502c0f56c4e3ae72f98e55d88727225444f500775c0074)
haylen_patched_package_key(recastnavigation_cache_key ${recastnavigation_hash} ${recastnavigation_patches})
CPMAddPackage(
  NAME recastnavigation
  URL "https://github.com/recastnavigation/recastnavigation/archive/refs/tags/v1.6.0.tar.gz"
  URL_HASH SHA256=${recastnavigation_hash}
  PATCHES ${recastnavigation_patches}
  CUSTOM_CACHE_KEY ${recastnavigation_cache_key}
  DOWNLOAD_ONLY YES
)
haylen_license(recast NAME "Recast Navigation" SPDX Zlib FILES "${recastnavigation_SOURCE_DIR}/License.txt" TARGETS haylen-recast PACKAGES recastnavigation)

# The transcoder of Basis Universal turns the textures of KTX2 files in ETC1S, UASTC, UASTC HDR and ASTC HDR into the compressed format that each device samples, behind `graphics::BasisTexture`. The engine compiles its one source in a library of its own, and the model tool of the desktop SDK compiles its encoder too, which writes the textures of apps in ETC1S, UASTC, UASTC HDR, BC7 and BC6H. A patch builds both on the Zstandard of the engine instead of the copy that the project bundles, another leaves the readers and writers of image files out of the encoder, since the tool hands it the pixels that the engine decoded, and a third refuses a damaged file wherever the transcoder asserts on what the file holds.
set(basis_universal_patches "${CMAKE_CURRENT_LIST_DIR}/patches/basis-universal-engine-zstd.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/basis-universal-encoder-pixels.patch" "${CMAKE_CURRENT_LIST_DIR}/patches/basis-universal-damaged-files.patch")
set(basis_universal_hash e1b418c145136c0c53a90222b22020bba1f9a839f2b3cdf5ac1c232e653d926d)
haylen_patched_package_key(basis_universal_cache_key ${basis_universal_hash} ${basis_universal_patches})
CPMAddPackage(
  NAME basis_universal
  URL "https://github.com/BinomialLLC/basis_universal/archive/refs/tags/v2_50_final_snapshot.tar.gz"
  URL_HASH SHA256=${basis_universal_hash}
  PATCHES ${basis_universal_patches}
  CUSTOM_CACHE_KEY ${basis_universal_cache_key}
  DOWNLOAD_ONLY YES
)
haylen_license(basis-universal NAME "Basis Universal" SPDX Apache-2.0 FILES "${basis_universal_SOURCE_DIR}/NOTICE" "${basis_universal_SOURCE_DIR}/LICENSE" TARGETS haylen-basis-transcoder PACKAGES basis_universal)

# Zstandard decompresses the layers of Tiled maps, and it compresses every chunk of protected content on its own, which keeps random access and decodes faster than the other codecs at a similar ratio.
CPMAddPackage(
  NAME zstd
  URL "https://github.com/facebook/zstd/archive/refs/tags/v1.6.0.tar.gz"
  URL_HASH SHA256=289bb207935e5b4f241239f9832e665fa6b9636c3f87f479e125371e13842b8e
  SOURCE_SUBDIR build/cmake
  OPTIONS
    "ZSTD_BUILD_PROGRAMS OFF"
    "ZSTD_BUILD_TESTS OFF"
    "ZSTD_BUILD_SHARED OFF"
    "ZSTD_BUILD_STATIC ON"
    "ZSTD_BUILD_COMPRESSION ON"
    "ZSTD_BUILD_DICTBUILDER OFF"
    "ZSTD_LEGACY_SUPPORT OFF"
    "ZSTD_MULTITHREAD_SUPPORT OFF"
  SYSTEM YES
)
haylen_license(zstd NAME "Zstandard" SPDX BSD-3-Clause FILES "${zstd_SOURCE_DIR}/LICENSE" TARGETS libzstd_static PACKAGES zstd)
haylen_disable_warnings(libzstd_static)

# The decoder of libwebp reads WebP images, lossy, lossless and with alpha, behind `graphics::Image::decode`, on every target, the web included. The engine links its decoder alone, without threads of its own, since images decode on the task pool.
CPMAddPackage(
  NAME libwebp
  VERSION 1.6.0
  URL "https://github.com/webmproject/libwebp/archive/refs/tags/v1.6.0.tar.gz"
  URL_HASH SHA256=93a852c2b3efafee3723efd4636de855b46f9fe1efddd607e1f42f60fc8f2136
  OPTIONS
    "WEBP_BUILD_ANIM_UTILS OFF"
    "WEBP_BUILD_CWEBP OFF"
    "WEBP_BUILD_DWEBP OFF"
    "WEBP_BUILD_GIF2WEBP OFF"
    "WEBP_BUILD_IMG2WEBP OFF"
    "WEBP_BUILD_VWEBP OFF"
    "WEBP_BUILD_WEBPINFO OFF"
    "WEBP_BUILD_LIBWEBPMUX OFF"
    "WEBP_BUILD_WEBPMUX OFF"
    "WEBP_BUILD_EXTRAS OFF"
    "WEBP_USE_THREAD OFF"
  EXCLUDE_FROM_ALL YES
  SYSTEM YES
)
haylen_license(libwebp NAME "libwebp" SPDX BSD-3-Clause FILES "${libwebp_SOURCE_DIR}/COPYING" TARGETS webpdecoder webpdecode webpdspdecode webputilsdecode PACKAGES libwebp)
# On Android the decoder asks the processor what it runs through a source file of the NDK.
if(TARGET cpufeatures-webp)
  haylen_license(android-cpufeatures NAME "Android cpufeatures" SPDX BSD-2-Clause SECTION "${ANDROID_NDK}/sources/android/cpufeatures/cpu-features.c" "Copyright (C)" "SUCH DAMAGE." TARGETS cpufeatures-webp)
endif()
haylen_disable_warnings(webpdecoder webpdecode webpdspdecode webputilsdecode)
# The decoder gives its users the root of its sources, while its headers sit under `src/` by the names they install with, such as `webp/decode.h`, so the engine adds that folder.
target_include_directories(webpdecoder SYSTEM INTERFACE "$<BUILD_INTERFACE:${libwebp_SOURCE_DIR}/src>")
# The decoder links the math library by name, which Apple platforms keep in libSystem, so the Apple linker would warn about the duplicate, as it does for Clipper2.
if(APPLE)
  set_property(TARGET webpdecoder PROPERTY INTERFACE_LINK_LIBRARIES "")
endif()

# Monocypher gives protected content its authenticated encryption (XChaCha20-Poly1305), its hashes and key derivation (BLAKE2b) and its manifest signatures (Ed25519). It is an audited C library of two files without dependencies, so it builds the same on every target, the web included, and the release pinned here fixes a timing leak of its signatures.
CPMAddPackage(
  NAME monocypher
  VERSION 4.0.3
  URL "https://github.com/LoupVaillant/Monocypher/releases/download/4.0.3/monocypher-4.0.3.tar.gz"
  URL_HASH SHA256=8cc9bc341a66249016db9bd70e9142d8d0aef9945973744b1ac05dbc55d8ee66
  DOWNLOAD_ONLY YES
)
haylen_license(monocypher NAME "Monocypher" SPDX "BSD-2-Clause OR CC0-1.0" FILES "${monocypher_SOURCE_DIR}/LICENCE.md" TARGETS haylen-monocypher PACKAGES monocypher)

# The Vulkan device draws through the headers of Vulkan, opens the loader of the system at run time through volk and allocates its memory through the Vulkan Memory Allocator, so building it needs no Vulkan SDK.
if("vulkan" IN_LIST HAYLEN_GRAPHICS_APIS)
  CPMAddPackage(
    NAME vulkan_headers
    URL "https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v1.4.367.tar.gz"
    URL_HASH SHA256=0df7d58b5df617e0a6a17dec521af459206719f9c7cb12d05d09275597c16f70
    DOWNLOAD_ONLY YES
  )
  haylen_license(vulkan-headers NAME "Vulkan Headers" SPDX "Apache-2.0 OR MIT" FILES "${vulkan_headers_SOURCE_DIR}/LICENSE.md" "${vulkan_headers_SOURCE_DIR}/LICENSES/MIT.txt" TARGETS haylen-volk PACKAGES vulkan_headers)
  CPMAddPackage(
    NAME volk
    URL "https://github.com/zeux/volk/archive/refs/tags/1.4.350.tar.gz"
    URL_HASH SHA256=e47c6efe5294bb03729a976b385864bba5daf46ec60f0bdea11e1d1446345f9a
    DOWNLOAD_ONLY YES
  )
  haylen_license(volk NAME "volk" SPDX MIT FILES "${volk_SOURCE_DIR}/LICENSE.md" TARGETS haylen-volk PACKAGES volk)
  # The allocator keeps one empty memory block of each memory type once its allocations are freed, so a patch adds the function that frees the empty blocks, which the device calls some time after a burst of loads and when the system runs low on memory.
  set(vulkan_memory_allocator_patches "${CMAKE_CURRENT_LIST_DIR}/patches/vulkan-memory-allocator-empty-blocks.patch")
  set(vulkan_memory_allocator_hash c5f3db848fca9cb9726b41f256cc3007773321fa92a86d1e0902e66474e8a9e3)
  haylen_patched_package_key(vulkan_memory_allocator_cache_key ${vulkan_memory_allocator_hash} ${vulkan_memory_allocator_patches})
  CPMAddPackage(
    NAME vulkan_memory_allocator
    URL "https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator/archive/refs/tags/v3.5.0.tar.gz"
    URL_HASH SHA256=${vulkan_memory_allocator_hash}
    PATCHES ${vulkan_memory_allocator_patches}
    CUSTOM_CACHE_KEY ${vulkan_memory_allocator_cache_key}
    DOWNLOAD_ONLY YES
  )
  haylen_license(vulkan-memory-allocator NAME "Vulkan Memory Allocator" SPDX MIT FILES "${vulkan_memory_allocator_SOURCE_DIR}/LICENSE.txt" TARGETS haylen-vulkan-memory-allocator PACKAGES vulkan_memory_allocator)
endif()

# V-HACD splits a concave mesh into convex hulls, which the model tool writes into glTF files for the bodies that move. Only the model tool of the desktop SDK compiles it, so no app carries it.
if((HAYLEN_BUILD_TOOLS OR HAYLEN_BUILD_TESTS) AND HAYLEN_DESKTOP)
  CPMAddPackage(
    NAME vhacd
    URL "https://github.com/kmammou/v-hacd/archive/refs/tags/v4.1.0.tar.gz"
    URL_HASH SHA256=9fe895cd10ec995d2171b11bde97aaaa221b418a3aaed0f5d9a068ae057d626b
    DOWNLOAD_ONLY YES
  )
  haylen_license(v-hacd NAME "V-HACD" SPDX BSD-3-Clause FILES "${vhacd_SOURCE_DIR}/LICENSE" PACKAGES vhacd)
endif()

# TinyEXR reads OpenEXR images, which the model tool of the desktop SDK converts into KTX2 textures of half floats while it builds an app, so no app carries it and no device decodes an OpenEXR file. A patch builds its Zstandard codec on the Zstandard of the engine, and another one compiles it with MSVC.
if((HAYLEN_BUILD_TOOLS OR HAYLEN_BUILD_TESTS) AND HAYLEN_DESKTOP)
  set(tinyexr_patches
    "${CMAKE_CURRENT_LIST_DIR}/patches/tinyexr-engine-zstd.patch"
    "${CMAKE_CURRENT_LIST_DIR}/patches/tinyexr-msvc.patch"
  )
  set(tinyexr_hash 7dc6d615b00e67dd044d9c4c167d6e2ea95e56db6ba41dbd46d2b9ff0bcfb0ab)
  haylen_patched_package_key(tinyexr_cache_key ${tinyexr_hash} ${tinyexr_patches})
  CPMAddPackage(
    NAME tinyexr
    URL "https://github.com/syoyo/tinyexr/archive/refs/tags/v3.5.0.tar.gz"
    URL_HASH SHA256=${tinyexr_hash}
    PATCHES ${tinyexr_patches}
    CUSTOM_CACHE_KEY ${tinyexr_cache_key}
    DOWNLOAD_ONLY YES
  )
  haylen_license(tinyexr NAME "TinyEXR" SPDX BSD-3-Clause FILES "${tinyexr_SOURCE_DIR}/LICENSE" "${tinyexr_SOURCE_DIR}/NOTICE" PACKAGES tinyexr)
endif()

# The encoder of ASTC writes the textures of apps in ASTC while the model tool of the desktop SDK builds them, so no app carries it.
if((HAYLEN_BUILD_TOOLS OR HAYLEN_BUILD_TESTS) AND HAYLEN_DESKTOP)
  CPMAddPackage(
    NAME astc_encoder
    URL "https://github.com/ARM-software/astc-encoder/archive/refs/tags/5.7.1.tar.gz"
    URL_HASH SHA256=37ff3928c4c156fb3ac0d1adb5df144ff9c5cdbc8a8e1ffeb20229cc7f35c767
    DOWNLOAD_ONLY YES
  )
  haylen_license(astc-encoder NAME "ASTC Encoder" SPDX Apache-2.0 FILES "${astc_encoder_SOURCE_DIR}/LICENSE.txt" PACKAGES astc_encoder)
endif()

# The WebGPU device draws through Emdawnwebgpu, the port of Dawn for Emscripten, which the web builds compile and link through its port file, pinned here to a release of Dawn instead of the release that the port of Emscripten names.
# Destroying a buffer ends its pending mapping, and the bindings forget the record of that mapping by the address of the buffer only once the browser settles it, when the address may already belong to a later buffer that maps, which then loses the record of its own mapping. So a patch forgets the record only while it is still the one of that mapping.
if("webGpu" IN_LIST HAYLEN_GRAPHICS_APIS)
  set(emdawnwebgpu_patches "${CMAKE_CURRENT_LIST_DIR}/patches/emdawnwebgpu-map-records.patch")
  set(emdawnwebgpu_hash 1e692bdbca891a4e206d100cef92e6fa3271336b4c81ad59d9df73e9a48403b7)
  haylen_patched_package_key(emdawnwebgpu_cache_key ${emdawnwebgpu_hash} ${emdawnwebgpu_patches})
  CPMAddPackage(
    NAME emdawnwebgpu
    URL "https://github.com/google/dawn/releases/download/v20261130.202036/emdawnwebgpu_pkg-v20261130.202036.zip"
    URL_HASH SHA256=${emdawnwebgpu_hash}
    PATCHES ${emdawnwebgpu_patches}
    CUSTOM_CACHE_KEY ${emdawnwebgpu_cache_key}
    DOWNLOAD_ONLY YES
  )
  haylen_license(emdawnwebgpu NAME "Emdawnwebgpu" SPDX "(MIT OR NCSA) AND BSD-3-Clause" FILES "${emdawnwebgpu_SOURCE_DIR}/webgpu/src/LICENSE" "${emdawnwebgpu_SOURCE_DIR}/webgpu_cpp/LICENSE" TARGETS haylen-gpu PACKAGES emdawnwebgpu)
endif()

# The engine tests run on GoogleTest, which the SDK of the desktops also carries in its test kit for the tests of plugins.
if((HAYLEN_BUILD_TESTS AND (HAYLEN_DESKTOP OR HAYLEN_GPU_TESTS_ALONE)) OR (HAYLEN_BUILD_SDK AND HAYLEN_DESKTOP))
  CPMAddPackage(
    NAME googletest
    URL "https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz"
    URL_HASH SHA256=6e3191c1455468b3fc35a417fb565c1c5071aee1b7e7f85e30cf48a98d37d8b5
    OPTIONS "BUILD_GMOCK OFF" "INSTALL_GTEST OFF" "gtest_force_shared_crt ON"
    SYSTEM YES
  )
  haylen_license(googletest NAME "GoogleTest" SPDX BSD-3-Clause FILES "${googletest_SOURCE_DIR}/LICENSE" TARGETS gtest gtest_main PACKAGES googletest)
  haylen_disable_warnings(gtest gtest_main)
endif()

if(ANDROID)
  set(game_activity_dir "${games_activity_SOURCE_DIR}/prefab/modules/game-activity_static")
  add_library(haylen-game-activity STATIC IMPORTED)
  set_target_properties(haylen-game-activity PROPERTIES IMPORTED_LOCATION "${game_activity_dir}/libs/android.${ANDROID_ABI}/libgame-activity_static.a")
  target_include_directories(haylen-game-activity SYSTEM INTERFACE "${game_activity_dir}/include")

  set(frame_pacing_dir "${games_frame_pacing_SOURCE_DIR}/prefab/modules/swappy_static")
  add_library(haylen-frame-pacing STATIC IMPORTED)
  set_target_properties(haylen-frame-pacing PROPERTIES IMPORTED_LOCATION "${frame_pacing_dir}/libs/android.${ANDROID_ABI}/libswappy_static.a")
  target_include_directories(haylen-frame-pacing SYSTEM INTERFACE "${frame_pacing_dir}/include")
  target_link_libraries(haylen-frame-pacing INTERFACE android log)
endif()

add_library(haylen-stb INTERFACE)
target_include_directories(haylen-stb SYSTEM INTERFACE "${stb_SOURCE_DIR}")

# The SVG reader and rasterizer compile in a library of their own, which keeps the warnings of the engine off their code.
add_library(haylen-nanosvg STATIC "${CMAKE_CURRENT_LIST_DIR}/../src/graphics/NanoSvgImpl.c")
target_include_directories(haylen-nanosvg SYSTEM PUBLIC "${nanosvg_SOURCE_DIR}/src")

add_library(haylen-fast-float INTERFACE)
target_include_directories(haylen-fast-float SYSTEM INTERFACE "${fast_float_SOURCE_DIR}/include")

# The amalgamated source of HarfBuzz builds its OpenType shaper alone, without the shapers of legacy and AAT fonts. It reads every font file of the engine, its rasterizer paints the color glyphs of COLR fonts, and its readers of bitmap glyphs find the PNG pictures of emoji. The reader of SVG glyphs stays out, since the engine draws none.
add_library(haylen-harfbuzz STATIC "${harfbuzz_SOURCE_DIR}/src/harfbuzz.cc" "${harfbuzz_SOURCE_DIR}/src/hb-raster-draw.cc" "${harfbuzz_SOURCE_DIR}/src/hb-raster-image.cc" "${harfbuzz_SOURCE_DIR}/src/hb-raster-paint.cc")
target_include_directories(haylen-harfbuzz SYSTEM PUBLIC "${harfbuzz_SOURCE_DIR}/src")
target_compile_definitions(haylen-harfbuzz PRIVATE HB_MINI HB_NO_SVG)

# Only the outlines of msdfgen build, with the distance to each of their edges, since the engine makes the fields itself.
set(msdfgen_sources Contour convergent-curve-ordering edge-segments EdgeHolder equation-solver Scanline Shape)
list(TRANSFORM msdfgen_sources PREPEND "${msdfgen_SOURCE_DIR}/core/")
list(TRANSFORM msdfgen_sources APPEND ".cpp")
add_library(haylen-msdfgen STATIC ${msdfgen_sources})
target_include_directories(haylen-msdfgen SYSTEM PUBLIC "${msdfgen_SOURCE_DIR}")
target_compile_definitions(haylen-msdfgen PUBLIC MSDFGEN_PUBLIC= MSDFGEN_USE_CPP11)

add_library(haylen-sheenbidi STATIC "${sheenbidi_SOURCE_DIR}/Source/SheenBidi.c")
target_include_directories(haylen-sheenbidi SYSTEM PUBLIC "${sheenbidi_SOURCE_DIR}/Headers" PRIVATE "${sheenbidi_SOURCE_DIR}/Source")
target_compile_definitions(haylen-sheenbidi PRIVATE SB_CONFIG_UNITY)

set(unibreak_dir "${libunibreak_SOURCE_DIR}/src")
add_library(haylen-unibreak STATIC "${unibreak_dir}/unibreakbase.c" "${unibreak_dir}/unibreakdef.c" "${unibreak_dir}/linebreak.c" "${unibreak_dir}/linebreakdata.c" "${unibreak_dir}/linebreakdef.c" "${unibreak_dir}/eastasianwidthdef.c" "${unibreak_dir}/emojidef.c" "${unibreak_dir}/graphemebreak.c")
target_include_directories(haylen-unibreak SYSTEM PUBLIC "${unibreak_dir}")

# PCRE2 builds its library of 8-bit code units alone, with Unicode and without its compiler of machine code, since some platforms let no app make memory that runs. Its generic configuration, its generic header and its default tables of characters take their working names in the build tree, as its guide to builds without its own tools describes.
set(pcre2_dir "${pcre2_SOURCE_DIR}/src")
set(pcre2_generated "${CMAKE_CURRENT_BINARY_DIR}/pcre2")
configure_file("${pcre2_dir}/config.h.generic" "${pcre2_generated}/config.h" COPYONLY)
configure_file("${pcre2_dir}/pcre2.h.generic" "${pcre2_generated}/pcre2.h" COPYONLY)
configure_file("${pcre2_dir}/pcre2_chartables.c.dist" "${pcre2_generated}/pcre2_chartables.c" COPYONLY)
set(pcre2_sources auto_possess chkdint compile compile_cgroup compile_class config context convert dfa_match error extuni find_bracket jit_compile maketables match match_data match_next newline ord2utf pattern_info script_run serialize string_utils study substitute substring tables ucd valid_utf xclass)
list(TRANSFORM pcre2_sources PREPEND "${pcre2_dir}/pcre2_")
list(TRANSFORM pcre2_sources APPEND ".c")
add_library(haylen-pcre2 STATIC ${pcre2_sources} "${pcre2_generated}/pcre2_chartables.c")
target_include_directories(haylen-pcre2 SYSTEM PUBLIC "${pcre2_generated}" PRIVATE "${pcre2_dir}")
target_compile_definitions(haylen-pcre2 PUBLIC PCRE2_CODE_UNIT_WIDTH=8 PCRE2_STATIC PRIVATE HAVE_CONFIG_H SUPPORT_UNICODE)

# The optional file of Monocypher holds Ed25519 with SHA-512, the signature scheme of manifests.
add_library(haylen-monocypher STATIC "${monocypher_SOURCE_DIR}/src/monocypher.c" "${monocypher_SOURCE_DIR}/src/optional/monocypher-ed25519.c")
target_include_directories(haylen-monocypher SYSTEM PUBLIC "${monocypher_SOURCE_DIR}/src" "${monocypher_SOURCE_DIR}/src/optional")

add_library(haylen-miniaudio STATIC "${CMAKE_CURRENT_LIST_DIR}/../src/audio/MiniaudioImpl.c")
target_include_directories(haylen-miniaudio SYSTEM PUBLIC "${miniaudio_SOURCE_DIR}")
target_compile_definitions(haylen-miniaudio PUBLIC MA_NO_GENERATION MA_NO_ENCODING MA_NO_RESOURCE_MANAGER)
if(ANDROID)
  target_compile_definitions(haylen-miniaudio PUBLIC MA_NO_OPENSL)
  target_link_libraries(haylen-miniaudio PUBLIC log)
elseif(APPLE)
  # The miniaudio library links the audio frameworks of the system instead of opening them while it runs, which it does on macOS otherwise, so the engine references the frameworks that it lists.
  target_compile_definitions(haylen-miniaudio PUBLIC MA_NO_RUNTIME_LINKING)
  target_link_libraries(haylen-miniaudio PUBLIC "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
  if(HAYLEN_PLATFORM STREQUAL "ios" OR HAYLEN_PLATFORM STREQUAL "tvos")
    # The miniaudio library manages the `AVAudioSession` on iOS and tvOS, so its implementation compiles as Objective-C there.
    set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/../src/audio/MiniaudioImpl.c" PROPERTIES LANGUAGE OBJC)
    target_link_libraries(haylen-miniaudio PUBLIC "-framework AVFoundation")
  endif()
elseif(HAYLEN_PLATFORM STREQUAL "web")
  # Browsers play through the AudioWorklet output of the engine, `src/runtime/web/AudioOutput`, so miniaudio keeps only its custom backend there.
  target_compile_definitions(haylen-miniaudio PUBLIC MA_ENABLE_ONLY_SPECIFIC_BACKENDS MA_ENABLE_CUSTOM)
elseif(HAYLEN_PLATFORM STREQUAL "linux")
  target_link_libraries(haylen-miniaudio PUBLIC ${CMAKE_DL_LIBS} m pthread)
endif()

# The Ogg Vorbis decoder of stb that miniaudio vendors builds into a library of its own, which only the plugin `haylen.audio.vorbis` links, so an app that removes the plugin holds none of it.
add_library(haylen-stb-vorbis STATIC "${CMAKE_CURRENT_LIST_DIR}/../src/audio/VorbisImpl.c")
target_include_directories(haylen-stb-vorbis SYSTEM PUBLIC "${miniaudio_SOURCE_DIR}")

# The sources of Opus that decode, in floats and in plain C, whose decoder gains nothing from the instructions that its encoder picks for each processor, so every platform compiles the same ones. Its temporary arrays lie on the stack through `alloca`, which every compiler has, and its checks of a damaged packet stay on.
set(opus_sources
  celt/bands celt/celt celt/celt_decoder celt/celt_lpc celt/cwrs celt/entcode celt/entdec celt/entenc celt/kiss_fft celt/laplace celt/mathops celt/mdct celt/modes celt/pitch celt/quant_bands celt/rate celt/vq
  silk/CNG silk/LPC_analysis_filter silk/LPC_fit silk/LPC_inv_pred_gain silk/NLSF2A silk/NLSF_decode silk/NLSF_stabilize silk/NLSF_unpack silk/PLC silk/bwexpander silk/bwexpander_32 silk/code_signs silk/dec_API silk/decode_core silk/decode_frame silk/decode_indices silk/decode_parameters silk/decode_pitch silk/decode_pulses silk/decoder_set_fs silk/gain_quant silk/init_decoder silk/lin2log silk/log2lin silk/pitch_est_tables silk/resampler silk/resampler_private_AR2 silk/resampler_private_IIR_FIR silk/resampler_private_down_FIR silk/resampler_private_up2_HQ silk/resampler_rom silk/shell_coder silk/sort silk/stereo_MS_to_LR silk/stereo_decode_pred silk/sum_sqr_shift silk/table_LSF_cos silk/tables_LTP silk/tables_NLSF_CB_NB_MB silk/tables_NLSF_CB_WB silk/tables_gain silk/tables_other silk/tables_pitch_lag silk/tables_pulses_per_block
  src/extensions src/opus src/opus_decoder src/opus_multistream src/opus_multistream_decoder
)
list(TRANSFORM opus_sources PREPEND "${opus_SOURCE_DIR}/")
list(TRANSFORM opus_sources APPEND ".c")
add_library(haylen-opus STATIC ${opus_sources})
target_include_directories(haylen-opus SYSTEM PUBLIC "${opus_SOURCE_DIR}/include" PRIVATE "${opus_SOURCE_DIR}" "${opus_SOURCE_DIR}/celt" "${opus_SOURCE_DIR}/silk" "${opus_SOURCE_DIR}/silk/float")
target_compile_definitions(haylen-opus PRIVATE OPUS_BUILD USE_ALLOCA ENABLE_HARDENING HAVE_ALLOCA_H HAVE_LRINT HAVE_LRINTF)
haylen_disable_warnings(haylen-opus)

# Polygon references take 64 bits, so a world of any number of tiles keeps enough bits for its tiles and their polygons, and the query filter is virtual, so the filters of `navigation3d` pass polygons by their area. Both change the layout of the headers of Detour, so every source that includes them compiles with them.
set(recast_dir "${recastnavigation_SOURCE_DIR}")
file(GLOB recast_sources "${recast_dir}/Recast/Source/*.cpp" "${recast_dir}/Detour/Source/*.cpp" "${recast_dir}/DetourCrowd/Source/*.cpp" "${recast_dir}/DetourTileCache/Source/*.cpp")
add_library(haylen-recast STATIC ${recast_sources})
target_include_directories(haylen-recast SYSTEM PUBLIC "${recast_dir}/Recast/Include" "${recast_dir}/Detour/Include" "${recast_dir}/DetourCrowd/Include" "${recast_dir}/DetourTileCache/Include")
target_compile_definitions(haylen-recast PUBLIC DT_POLYREF64 DT_VIRTUAL_QUERYFILTER)
haylen_disable_warnings(haylen-recast)

add_library(haylen-mikktspace STATIC "${mikktspace_SOURCE_DIR}/mikktspace.c")
target_include_directories(haylen-mikktspace SYSTEM PUBLIC "${mikktspace_SOURCE_DIR}")
haylen_disable_warnings(haylen-mikktspace)

file(GLOB meshoptimizer_sources "${meshoptimizer_SOURCE_DIR}/src/*.cpp")
add_library(haylen-meshoptimizer STATIC ${meshoptimizer_sources})
target_include_directories(haylen-meshoptimizer SYSTEM PUBLIC "${meshoptimizer_SOURCE_DIR}/src")
haylen_disable_warnings(haylen-meshoptimizer)

# The sources of Draco that decode meshes, which its own build lists among the sources of the decoder.
add_library(haylen-draco-decoder STATIC
  "${draco_SOURCE_DIR}/src/draco/attributes/attribute_octahedron_transform.cc"
  "${draco_SOURCE_DIR}/src/draco/attributes/attribute_quantization_transform.cc"
  "${draco_SOURCE_DIR}/src/draco/attributes/attribute_transform.cc"
  "${draco_SOURCE_DIR}/src/draco/attributes/geometry_attribute.cc"
  "${draco_SOURCE_DIR}/src/draco/attributes/point_attribute.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/attributes_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/kd_tree_attributes_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_attribute_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_attribute_decoders_controller.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_integer_attribute_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_normal_attribute_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_quantization_attribute_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/bit_coders/adaptive_rans_bit_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/bit_coders/direct_bit_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/bit_coders/rans_bit_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/bit_coders/symbol_bit_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/decode.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/draco_compression_options.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/entropy/shannon_entropy.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/entropy/symbol_decoding.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/mesh/mesh_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/mesh/mesh_edgebreaker_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/mesh/mesh_edgebreaker_decoder_impl.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/mesh/mesh_sequential_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/point_cloud/algorithms/dynamic_integer_points_kd_tree_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/point_cloud/algorithms/float_points_tree_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/point_cloud/point_cloud_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/point_cloud/point_cloud_kd_tree_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/point_cloud/point_cloud_sequential_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/core/bit_utils.cc"
  "${draco_SOURCE_DIR}/src/draco/core/data_buffer.cc"
  "${draco_SOURCE_DIR}/src/draco/core/decoder_buffer.cc"
  "${draco_SOURCE_DIR}/src/draco/core/divide.cc"
  "${draco_SOURCE_DIR}/src/draco/core/draco_types.cc"
  "${draco_SOURCE_DIR}/src/draco/core/hash_utils.cc"
  "${draco_SOURCE_DIR}/src/draco/core/options.cc"
  "${draco_SOURCE_DIR}/src/draco/core/quantization_utils.cc"
  "${draco_SOURCE_DIR}/src/draco/mesh/corner_table.cc"
  "${draco_SOURCE_DIR}/src/draco/mesh/mesh.cc"
  "${draco_SOURCE_DIR}/src/draco/mesh/mesh_attribute_corner_table.cc"
  "${draco_SOURCE_DIR}/src/draco/metadata/geometry_metadata.cc"
  "${draco_SOURCE_DIR}/src/draco/metadata/metadata.cc"
  "${draco_SOURCE_DIR}/src/draco/metadata/metadata_decoder.cc"
  "${draco_SOURCE_DIR}/src/draco/point_cloud/point_cloud.cc"
)
# The build of Draco writes the header of its features when it configures, so the engine writes the one of the default build of Draco.
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/draco/draco/draco_features.h" CONTENT "#pragma once\n#define DRACO_POINT_CLOUD_COMPRESSION_SUPPORTED\n#define DRACO_MESH_COMPRESSION_SUPPORTED\n#define DRACO_NORMAL_ENCODING_SUPPORTED\n#define DRACO_STANDARD_EDGEBREAKER_SUPPORTED\n#define DRACO_PREDICTIVE_EDGEBREAKER_SUPPORTED\n#define DRACO_BACKWARDS_COMPATIBILITY_SUPPORTED\n#define DRACO_ATTRIBUTE_INDICES_DEDUPLICATION_SUPPORTED\n#define DRACO_ATTRIBUTE_VALUES_DEDUPLICATION_SUPPORTED\n")
target_include_directories(haylen-draco-decoder SYSTEM PUBLIC "${draco_SOURCE_DIR}/src" "${CMAKE_CURRENT_BINARY_DIR}/draco")
haylen_disable_warnings(haylen-draco-decoder)

# The sources of Draco that encode meshes, which only the plugin `haylen.gltf.draco` links.
add_library(haylen-draco-encoder STATIC
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/attributes_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/prediction_schemes/prediction_scheme_encoder_factory.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_attribute_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_attribute_encoders_controller.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_integer_attribute_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_normal_attribute_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/attributes/sequential_quantization_attribute_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/bit_coders/adaptive_rans_bit_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/bit_coders/direct_bit_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/bit_coders/rans_bit_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/bit_coders/symbol_bit_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/entropy/symbol_encoding.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/mesh/mesh_edgebreaker_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/mesh/mesh_edgebreaker_encoder_impl.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/mesh/mesh_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/mesh/mesh_sequential_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/compression/point_cloud/point_cloud_encoder.cc"
  "${draco_SOURCE_DIR}/src/draco/core/encoder_buffer.cc"
  "${draco_SOURCE_DIR}/src/draco/mesh/mesh_misc_functions.cc"
  "${draco_SOURCE_DIR}/src/draco/metadata/metadata_encoder.cc"
)
target_link_libraries(haylen-draco-encoder PUBLIC haylen-draco-decoder)
haylen_disable_warnings(haylen-draco-encoder)

# A boolean runs on one worker of the job system, so Manifold starts no threads of its own, which keeps the order of its triangles the same on every machine, and it reads and writes no files.
add_library(haylen-manifold STATIC
  "${manifold_SOURCE_DIR}/src/boolean2.cpp"
  "${manifold_SOURCE_DIR}/src/boolean2_diagnostics.cpp"
  "${manifold_SOURCE_DIR}/src/boolean2_offset.cpp"
  "${manifold_SOURCE_DIR}/src/boolean2_predicates.cpp"
  "${manifold_SOURCE_DIR}/src/boolean2_sweep.cpp"
  "${manifold_SOURCE_DIR}/src/boolean3.cpp"
  "${manifold_SOURCE_DIR}/src/boolean_result.cpp"
  "${manifold_SOURCE_DIR}/src/constructors.cpp"
  "${manifold_SOURCE_DIR}/src/cross_section.cpp"
  "${manifold_SOURCE_DIR}/src/csg_tree.cpp"
  "${manifold_SOURCE_DIR}/src/edge_op.cpp"
  "${manifold_SOURCE_DIR}/src/execution_impl.cpp"
  "${manifold_SOURCE_DIR}/src/face_op.cpp"
  "${manifold_SOURCE_DIR}/src/impl.cpp"
  "${manifold_SOURCE_DIR}/src/manifold.cpp"
  "${manifold_SOURCE_DIR}/src/minkowski.cpp"
  "${manifold_SOURCE_DIR}/src/polygon.cpp"
  "${manifold_SOURCE_DIR}/src/properties.cpp"
  "${manifold_SOURCE_DIR}/src/quickhull.cpp"
  "${manifold_SOURCE_DIR}/src/sdf.cpp"
  "${manifold_SOURCE_DIR}/src/smoothing.cpp"
  "${manifold_SOURCE_DIR}/src/sort.cpp"
  "${manifold_SOURCE_DIR}/src/subdivision.cpp"
  "${manifold_SOURCE_DIR}/src/tree2d.cpp"
)
# The build of Manifold writes the header of its version when it configures, so the engine writes it from the same template with the version that the package is pinned to.
set(MANIFOLD_VERSION_MAJOR 4)
set(MANIFOLD_VERSION_MINOR 0)
set(MANIFOLD_VERSION_PATCH 0)
set(MANIFOLD_VERSION "${MANIFOLD_VERSION_MAJOR}.${MANIFOLD_VERSION_MINOR}.${MANIFOLD_VERSION_PATCH}")
configure_file("${manifold_SOURCE_DIR}/cmake/version.h.in" "${CMAKE_CURRENT_BINARY_DIR}/manifold/manifold/version.h" @ONLY)
target_include_directories(haylen-manifold SYSTEM PUBLIC "${manifold_SOURCE_DIR}/include" "${CMAKE_CURRENT_BINARY_DIR}/manifold")
target_compile_definitions(haylen-manifold PUBLIC MANIFOLD_PAR=-1 MANIFOLD_NO_IOSTREAM MANIFOLD_NO_FILESYSTEM)
if(MSVC)
  target_compile_options(haylen-manifold PRIVATE /bigobj)
endif()
haylen_disable_warnings(haylen-manifold)

# The unwrap runs on the job system of the engine, so xatlas starts no threads of its own, which also keeps it building where a page runs one thread.
add_library(haylen-xatlas STATIC "${xatlas_SOURCE_DIR}/source/xatlas/xatlas.cpp")
target_include_directories(haylen-xatlas SYSTEM PUBLIC "${xatlas_SOURCE_DIR}/source/xatlas")
target_compile_definitions(haylen-xatlas PRIVATE XA_MULTITHREADED=0)
haylen_disable_warnings(haylen-xatlas)

add_library(haylen-basis-transcoder STATIC "${basis_universal_SOURCE_DIR}/transcoder/basisu_transcoder.cpp")
target_include_directories(haylen-basis-transcoder SYSTEM PUBLIC "${basis_universal_SOURCE_DIR}/transcoder")
target_link_libraries(haylen-basis-transcoder PRIVATE libzstd_static)
# The engine transcodes only to the formats that its devices sample, so the tables of PVRTC, ATC, FXT1 and the two channels of EAC stay out of every app.
target_compile_definitions(haylen-basis-transcoder PRIVATE BASISD_SUPPORT_PVRTC1=0 BASISD_SUPPORT_PVRTC2=0 BASISD_SUPPORT_ATC=0 BASISD_SUPPORT_FXT1=0 BASISD_SUPPORT_ETC2_EAC_RG11=0)
# The encoder of the model tool checks its ASTC blocks with the decoder of the transcoder, which compiles only where both know that the decoder of Android stays out.
target_compile_definitions(haylen-basis-transcoder PUBLIC BASISU_DISABLE_ANDROID_ASTC_DECOMP=1)
haylen_disable_warnings(haylen-basis-transcoder)

haylen_check_dependency_memory(haylen-nanosvg haylen-harfbuzz haylen-msdfgen haylen-sheenbidi haylen-unibreak haylen-pcre2 haylen-monocypher haylen-miniaudio haylen-stb-vorbis haylen-opus haylen-recast haylen-mikktspace haylen-meshoptimizer haylen-draco-decoder haylen-manifold haylen-xatlas haylen-basis-transcoder)

# The loader of volk declares the functions of the surfaces of the windows of each platform, which the Vulkan device makes its swapchains on.
if("vulkan" IN_LIST HAYLEN_GRAPHICS_APIS)
  add_library(haylen-volk STATIC "${volk_SOURCE_DIR}/volk.c")
  target_include_directories(haylen-volk SYSTEM PUBLIC "${volk_SOURCE_DIR}" "${vulkan_headers_SOURCE_DIR}/include")
  target_link_libraries(haylen-volk PUBLIC ${CMAKE_DL_LIBS})
  if(WIN32)
    target_compile_definitions(haylen-volk PUBLIC VK_USE_PLATFORM_WIN32_KHR)
  elseif(ANDROID)
    target_compile_definitions(haylen-volk PUBLIC VK_USE_PLATFORM_ANDROID_KHR)
  elseif(HAYLEN_PLATFORM STREQUAL "linux")
    target_compile_definitions(haylen-volk PUBLIC VK_USE_PLATFORM_XLIB_KHR VK_USE_PLATFORM_WAYLAND_KHR)
  endif()

  # The allocator finds the functions of Vulkan through the two entry points of the loader that volk opens, and takes the headers of Vulkan that volk includes without the headers of the window systems.
  add_library(haylen-vulkan-memory-allocator STATIC "${CMAKE_CURRENT_LIST_DIR}/../src/gpu/vulkan/VulkanMemoryAllocatorImpl.cpp")
  target_include_directories(haylen-vulkan-memory-allocator SYSTEM PUBLIC "${vulkan_memory_allocator_SOURCE_DIR}/include")
  target_compile_definitions(haylen-vulkan-memory-allocator PUBLIC VMA_STATIC_VULKAN_FUNCTIONS=0 VMA_DYNAMIC_VULKAN_FUNCTIONS=1 VMA_VULKAN_HEADERS_ALREADY_INCLUDED)
  # The allocator compiles without the warnings of the engine, so it takes the definitions of the header of Windows that every target of the engine takes.
  if(WIN32)
    target_compile_definitions(haylen-vulkan-memory-allocator PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  endif()
  target_link_libraries(haylen-vulkan-memory-allocator PUBLIC haylen-volk)
endif()

haylen_check_licenses()
