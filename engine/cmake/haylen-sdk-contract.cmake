# Gives the targets of an installed SDK the number of its plugin contract as a compile definition, which no source reads.
# Ninja and Make compile a source again for a header only once the header is newer than the object, while the headers of an SDK keep the times of the sources that they come from, so an object of an earlier contract could stay beside a definition with the new number. The compile definition changes the command of every compile with the contract, so every source of a plugin compiles again.
function(haylen_follow_contract include_folder)
  set(header "${include_folder}/haylen/contract/c/HaylenContractVersion.h")
  file(STRINGS "${header}" line REGEX "HAYLEN_CONTRACT_VERSION = [0-9]+")
  string(REGEX REPLACE ".*HAYLEN_CONTRACT_VERSION = ([0-9]+).*" "\\1" version "${line}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${header}")
  foreach(target IN LISTS ARGN)
    set_property(TARGET ${target} APPEND PROPERTY INTERFACE_COMPILE_DEFINITIONS "HAYLEN_SDK_CONTRACT=${version}")
  endforeach()
endfunction()
