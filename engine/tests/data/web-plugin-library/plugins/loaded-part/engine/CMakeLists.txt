# The engine part of the plugin of the plugin library check, which "haylen plugin package" builds into the side module that the page loads.
cmake_minimum_required(VERSION 3.28...4.4)
project(loaded-part-engine LANGUAGES CXX)

find_package(haylen CONFIG REQUIRED)

add_library(haylen-plugin-loaded-part LoadedPart.cpp)
target_link_libraries(haylen-plugin-loaded-part PRIVATE haylen::native)
target_compile_features(haylen-plugin-loaded-part PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-loaded-part PROPERTIES CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
