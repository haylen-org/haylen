# The engine part of the plugin "native-test", built from the C++ source of the engine part that the engine tests add, which every app of the test project links in and the players load as a library. The tooling builds the target "haylen-plugin-native-test" against the SDK of the engine, whose target "haylen::native" gives it the headers of the contract and nlohmann/json.
cmake_minimum_required(VERSION 3.28...4.4)
project(native-test-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
find_package(Threads REQUIRED)

cmake_path(SET native_test NORMALIZE "${CMAKE_CURRENT_LIST_DIR}/../../../../../engine/tests/native")
# A page runs no threads besides the one of its frames, so the part does its work on that thread there.
if(HAYLEN_PLATFORM STREQUAL "web")
  set(native_test_workers "${native_test}/unavailable/NativeTestWorkers.cpp")
else()
  set(native_test_workers "${native_test}/NativeTestWorkers.cpp")
endif()

add_library(haylen-plugin-native-test "${native_test}/NativeTestPlugin.cpp" "${native_test_workers}")
target_link_libraries(haylen-plugin-native-test PRIVATE haylen::native Threads::Threads)
target_compile_features(haylen-plugin-native-test PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-native-test PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)

# The tooling maps the folder of the plugin, while these sources lie in the engine, so the project maps their folder itself.
if(NOT MSVC)
  target_compile_options(haylen-plugin-native-test PRIVATE "-ffile-prefix-map=${native_test}/=engine/tests/native/")
endif()
