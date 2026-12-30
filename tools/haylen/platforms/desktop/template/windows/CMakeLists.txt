# The Windows project of the app, which the tooling generates from `haylen.json` and the installed desktop SDK. The file `app.cmake` holds the values of the app and builds its executable with `haylen_add_app`.
cmake_minimum_required(VERSION 3.28...4.4)
project(App LANGUAGES C CXX RC)

# MSVC writes the debug information into each object instead of one PDB that every compile of a target shares, as the engine does, so parallel compiles never fail on that file and a compiler cache can keep the objects.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")

include(app.cmake)

# The executable shows the icon and the version of `resources/app.rc`, and the build merges the application manifest of `resources/app.manifest` with the one of the engine.
target_sources(main PRIVATE resources/app.rc resources/app.manifest)
# The engine links the C runtime of its configuration, so every configuration of the app does too.
set_target_properties(main PROPERTIES OUTPUT_NAME "${HAYLEN_APP_EXECUTABLE}" MSVC_RUNTIME_LIBRARY "${HAYLEN_MSVC_RUNTIME}")

# The installed app is the executable with its package in `app`, its native libraries next to it and the helper executables, files and licenses of its plugins.
install(TARGETS main RUNTIME DESTINATION .)
install(DIRECTORY "${HAYLEN_APP_CONTENT}/" DESTINATION app)
install(DIRECTORY "${HAYLEN_APP_NATIVE}/" DESTINATION .)
install(DIRECTORY "${HAYLEN_APP_FILES}/" DESTINATION . USE_SOURCE_PERMISSIONS)

# A release carries the C++ runtime of the compiler beside the executable, since Windows holds none and the package of Microsoft that installs it for every app asks for an administrator. The app, its plugins and the libraries of others share that one runtime, so memory passes between them.
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP ON)
include(InstallRequiredSystemLibraries)
install(PROGRAMS ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION . CONFIGURATIONS Release)

# Release builds sign every executable and library of the app that carries no valid signature of its own, the installer and its uninstaller when the environment of the build names a certificate, which `app.cmake` tells, as `signing.cmake` describes, and stay unsigned otherwise.
if(HAYLEN_APP_SIGNED)
  install(CODE "
    if(CMAKE_INSTALL_CONFIG_NAME STREQUAL \"Release\")
      execute_process(COMMAND \"${CMAKE_COMMAND}\" \"-DFOLDER=\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}\" -P \"${CMAKE_CURRENT_SOURCE_DIR}/signing.cmake\" COMMAND_ERROR_IS_FATAL ANY)
    endif()
  ")
  set(CPACK_INNOSETUP_SETUP_SignTool "haylen")
  set(CPACK_INNOSETUP_EXECUTABLE_ARGUMENTS "\"/Shaylen=$q${CMAKE_COMMAND}$q -DFILE=$f -P $q${CMAKE_CURRENT_SOURCE_DIR}/signing.cmake$q\"")
else()
  install(CODE "
    if(CMAKE_INSTALL_CONFIG_NAME STREQUAL \"Release\")
      message(STATUS \"The app stays unsigned, since the environment names no certificate. Name one with \\\"HAYLEN_WINDOWS_CERTIFICATE\\\" or \\\"HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT\\\" to sign it.\")
    endif()
  ")
endif()

# The installer, which Inno Setup makes through CPack, installs the app for the person or for every user, with a shortcut in the Start menu and an optional one on the desktop.
set(CPACK_GENERATOR INNOSETUP)
set(CPACK_VERBATIM_VARIABLES ON)
set(CPACK_PACKAGE_NAME "${HAYLEN_APP_NAME}")
set(CPACK_PACKAGE_VENDOR "${HAYLEN_APP_COMPANY}")
set(CPACK_PACKAGE_VERSION "${HAYLEN_APP_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${HAYLEN_APP_DESCRIPTION}")
set(CPACK_PACKAGE_HOMEPAGE_URL "${HAYLEN_APP_WEBSITE}")
# The install folder and the shortcuts take the name of the app without the characters that no file name of Windows holds, such as a colon.
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${HAYLEN_APP_FILE_NAME}")
set(CPACK_PACKAGE_FILE_NAME "${HAYLEN_APP_EXECUTABLE}-${HAYLEN_APP_VERSION}-setup")
# The shortcuts start the launcher that a plugin names, which starts the app, or the executable of the app itself.
set(CPACK_PACKAGE_EXECUTABLES "${HAYLEN_APP_LAUNCHER}" "${HAYLEN_APP_FILE_NAME}")
set(CPACK_CREATE_DESKTOP_LINKS "${HAYLEN_APP_LAUNCHER}")
# The script of the tooling starts the app at the end of the installer and registers the links and the files that open it.
set(CPACK_INNOSETUP_EXTRA_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/installer.iss")
set(CPACK_INNOSETUP_PROGRAM_MENU_FOLDER .)
set(CPACK_INNOSETUP_IGNORE_LICENSE_PAGE ON)
set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
# The installer speaks the language of Windows, one of those that Inno Setup brings, and asks for one only on a Windows of another language.
set(CPACK_INNOSETUP_LANGUAGES english arabic armenian brazilianPortuguese bulgarian catalan chineseSimplified chineseTraditional corsican czech danish dutch finnish french german hebrew hungarian icelandic italian japanese korean lithuanian norwegian polish portuguese russian slovak slovenian spanish swedish tamil thai turkish ukrainian)
set(CPACK_INNOSETUP_SETUP_ShowLanguageDialog auto)
set(CPACK_INNOSETUP_ICON_FILE "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.ico")
set(CPACK_INNOSETUP_SETUP_AppId "${HAYLEN_APP_IDENTIFIER}")
set(CPACK_INNOSETUP_SETUP_AppCopyright "${HAYLEN_APP_COPYRIGHT}")
set(CPACK_INNOSETUP_SETUP_UninstallDisplayIcon "{app}\\${HAYLEN_APP_EXECUTABLE}.exe")
set(CPACK_INNOSETUP_SETUP_PrivilegesRequiredOverridesAllowed "dialog")
# The installer refuses a Windows older than the oldest system version of the app, which "platforms.windows.minimumSystemVersion" of `haylen.json` or the SDK settles.
set(CPACK_INNOSETUP_SETUP_MinVersion "${HAYLEN_APP_MINIMUM_SYSTEM}")
if(CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|aarch64")
  set(CPACK_INNOSETUP_ARCHITECTURE arm64)
  set(CPACK_INNOSETUP_SETUP_ArchitecturesAllowed arm64)
else()
  set(CPACK_INNOSETUP_ARCHITECTURE x64)
  set(CPACK_INNOSETUP_SETUP_ArchitecturesAllowed x64compatible)
endif()
set(CPACK_INNOSETUP_SETUP_ArchitecturesInstallIn64BitMode "${CPACK_INNOSETUP_SETUP_ArchitecturesAllowed}")
include(CPack)
