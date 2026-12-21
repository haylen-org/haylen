# The engine part of the Native Demo plugin, a plugin of the engine contract that every app of the plugin links in and that the desktop player and "haylen-headless" load as a library. The tooling builds the target "haylen-plugin-native-demo" against the SDK of the engine, whose target "haylen::native" gives it the headers of the contract.
cmake_minimum_required(VERSION 3.28...4.4)
project(native-demo-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-native-demo NativeDemoEngine.cpp Contract.cpp HeldCallback.cpp LobbyData.cpp LoopbackPeer.cpp LoopbackTransport.cpp MemoryLobby.cpp MemoryMatchmaker.cpp)
target_link_libraries(haylen-plugin-native-demo PRIVATE haylen::native)
target_compile_features(haylen-plugin-native-demo PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-native-demo PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
