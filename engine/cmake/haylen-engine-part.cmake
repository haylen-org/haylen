# Keeps the symbols of the engine parts that a player loads as shared libraries of Linux to themselves.
#
# A shared library of Linux holds the C++ library of the sysroot, whose symbols are visible, and so are those of any other archive that a part links. Two parts of one app would then share the symbols of the one that loaded first, whatever compiler or version made the other. The version script leaves only the entries visible, so the exceptions, the types and the static objects of a part stay its own.
# The name `haylen-plugin-<id>` tells the target of a part from a native library, which links `target` for its headers too and exports the functions that Lua calls.
function(haylen_export_entries_alone target)
  set(is_shared "$<STREQUAL:$<TARGET_PROPERTY:TYPE>,SHARED_LIBRARY>")
  set(is_part "$<BOOL:$<LIST:FILTER,$<TARGET_PROPERTY:NAME>,INCLUDE,^haylen-plugin->>")
  target_link_options(${target} INTERFACE "$<$<AND:${is_shared},${is_part}>:LINKER:--version-script=${CMAKE_CURRENT_FUNCTION_LIST_DIR}/haylen-engine-part.map>")
endfunction()
