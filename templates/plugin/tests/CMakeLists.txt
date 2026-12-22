# The tests of the engine part of the {{TITLE}} plugin, which "haylen plugin test" builds against the desktop SDK of this machine and runs. They run the engine part through its definition with the fakes of the services of the plugin contract in place of the engine, from the test kit "haylen::test", which links GoogleTest.
cmake_minimum_required(VERSION 3.28...4.4)
project({{ID}}-tests LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)
add_subdirectory(../engine engine)

add_executable(haylen-plugin-{{ID}}-tests {{NAME}}EngineTests.cpp {{NAME}}ProcessTests.cpp)
target_link_libraries(haylen-plugin-{{ID}}-tests PRIVATE haylen-plugin-{{ID}} haylen::test)
target_compile_features(haylen-plugin-{{ID}}-tests PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-{{ID}}-tests PROPERTIES CXX_EXTENSIONS OFF)
