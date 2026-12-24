cmake_minimum_required(VERSION 3.28...4.4)

project(haylen-consumer-library LANGUAGES C CXX)

# The engine part of a plugin as the library of another vendor: it takes the headers of the installed SDK alone and links nothing of the engine, so its compiler, its runtime library and its options are its own. The command `haylen engine consumers` builds it with others than those of the SDK, and `haylen-consumer-server` loads it from the list that this project writes next to it.
find_package(haylen REQUIRED)

add_library(haylen-plugin-consumer-field SHARED FieldBackend.cpp FieldEngine.cpp FieldMesh.cpp)
target_link_libraries(haylen-plugin-consumer-field PRIVATE haylen::native)
target_compile_features(haylen-plugin-consumer-field PRIVATE cxx_std_20)
set_target_properties(haylen-plugin-consumer-field PROPERTIES
  CXX_EXTENSIONS OFF
  CXX_VISIBILITY_PRESET hidden
  VISIBILITY_INLINES_HIDDEN ON
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>"
)

file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/bin/haylen-plugins.json"
  CONTENT "{\"plugins\": [{\"id\": \"consumer-field\", \"library\": \"$<TARGET_FILE_NAME:haylen-plugin-consumer-field>\", \"entry\": \"haylen_plugin_consumer_field\", \"scope\": \"engine\", \"chooses\": [], \"parameters\": {}}]}\n"
)
