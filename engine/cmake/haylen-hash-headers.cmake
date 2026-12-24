# Writes the digest of the headers in the folder `HAYLEN_SDK_INCLUDE` into the file `HAYLEN_SDK_HEADERS_FILE`, which the CMake package of an SDK includes, as the install of the SDK ends.
# Ninja and Make compile a source again for a header only once the header is newer than the object, while the headers of an SDK keep the times of the sources that they come from, so an object of an earlier SDK could stay beside one of the new SDK that holds a changed class in another form. The package gives the digest to every compile as the definition `HAYLEN_SDK_HEADERS`, which no source reads and which changes the command of every compile with the headers, so all of the sources of a project compile again.
file(GLOB_RECURSE headers RELATIVE "${HAYLEN_SDK_INCLUDE}" "${HAYLEN_SDK_INCLUDE}/*")
list(SORT headers)
set(contents "")
foreach(header IN LISTS headers)
  file(SHA256 "${HAYLEN_SDK_INCLUDE}/${header}" digest)
  string(APPEND contents "${header} ${digest}\n")
endforeach()
string(SHA256 digest "${contents}")
string(SUBSTRING "${digest}" 0 16 digest)
file(WRITE "${HAYLEN_SDK_HEADERS_FILE}" "set(HAYLEN_SDK_HEADERS ${digest})\n")
