# The engine part of the {{TITLE}} plugin, a plugin of the engine contract that every app of the plugin links in and that the desktop player and "haylen-headless" load as a library. The tooling builds the target "haylen-plugin-{{ID}}" against the installed SDK of the engine, whose target "haylen::native" gives it the headers of the contract and nlohmann/json.
cmake_minimum_required(VERSION 3.28...4.4)
project({{ID}}-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-{{ID}} {{NAME}}Contract.cpp {{NAME}}Engine.cpp {{NAME}}Process.cpp)
target_link_libraries(haylen-plugin-{{ID}} PRIVATE haylen::native)
target_compile_features(haylen-plugin-{{ID}} PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-{{ID}} PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
