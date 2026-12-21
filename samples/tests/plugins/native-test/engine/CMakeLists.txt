# The engine part of the plugin "native-test", built from the C++ source of the engine part that the engine tests add, which every app of the test project links in and the players load as a library. The tooling builds the target "haylen-plugin-native-test" against the SDK of the engine, whose target "haylen::native" gives it the headers of the contract and nlohmann/json.
cmake_minimum_required(VERSION 3.28...4.4)
project(native-test-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
find_package(Threads REQUIRED)

add_library(haylen-plugin-native-test "${CMAKE_CURRENT_LIST_DIR}/../../../../../engine/tests/native/NativeTestPlugin.cpp")
target_link_libraries(haylen-plugin-native-test PRIVATE haylen::native Threads::Threads)
target_compile_features(haylen-plugin-native-test PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-native-test PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
