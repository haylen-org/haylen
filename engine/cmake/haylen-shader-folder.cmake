# Removes from `directory` every shader package that the list `packages` does not name, so the folder of the shader packages of a build tree holds exactly the packages of the current sources, and a package whose source left the engine never stays for the engine or an app to read. Every other file of the folder stays as it is.
function(haylen_keep_shader_packages directory)
  file(GLOB present "${directory}/*.shader")
  foreach(package IN LISTS present)
    if(NOT package IN_LIST ARGN)
      file(REMOVE "${package}")
    endif()
  endforeach()
endfunction()
