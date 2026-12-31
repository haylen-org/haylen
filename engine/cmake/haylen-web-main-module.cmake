# Links a program of the web as the main module of the dynamic linking of Emscripten, which loads side modules while it runs, such as the dynamic runtime of the web SDK with the engine parts of plugins.
# The file of the exports, which the tooling writes, names what the main module gives them. The link optimizes for `-O2` whatever the configuration compiles with, since from `-O3` on Emscripten drops each export that nothing in the page calls and that it needs itself, among them the stack pointer, `malloc` and `realloc`, without which no side module loads.
function(haylen_link_main_module target scope exports)
  target_link_options(${target} ${scope} -sMAIN_MODULE=2 -O2 "@${exports}")
  set(property LINK_DEPENDS)
  if(scope STREQUAL "INTERFACE")
    set(property INTERFACE_LINK_DEPENDS)
  endif()
  set_property(TARGET ${target} APPEND PROPERTY ${property} "${exports}")
endfunction()
