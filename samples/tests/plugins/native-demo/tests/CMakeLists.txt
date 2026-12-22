# The tests of the engine part of the Native Demo plugin, which "haylen plugin test" builds against the desktop SDK of this machine and runs. They run the process part through its definition with the harness of the test kit "haylen::test", which links GoogleTest.
cmake_minimum_required(VERSION 3.28...4.4)
project(native-demo-tests LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
add_subdirectory(../engine engine)

add_executable(haylen-plugin-native-demo-tests NativeDemoProcessTests.cpp)
target_link_libraries(haylen-plugin-native-demo-tests PRIVATE haylen-plugin-native-demo haylen::test)
target_compile_features(haylen-plugin-native-demo-tests PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-native-demo-tests PROPERTIES CXX_EXTENSIONS OFF)
