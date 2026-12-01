# Writes `OUTPUT` as a C++ source that defines the static method `SYMBOL` of `haylen::core::EmbeddedFiles`, which returns the bytes of `INPUT`.
# The bytes are written as 64-bit words in little-endian order, eight to an element, since a compiler holds every element of an initializer in memory and MSVC runs out of it on a shader package of many megabytes written one byte to an element.

file(READ "${INPUT}" content HEX)
string(LENGTH "${content}" length)
math(EXPR size "${length} / 2")
math(EXPR padding "(16 - ${length} % 16) % 16")
string(REPEAT "0" ${padding} zeros)
string(APPEND content "${zeros}")
math(EXPR words "(${size} + 7) / 8")

set(byte "([0-9a-f][0-9a-f])")
string(REGEX REPLACE "${byte}${byte}${byte}${byte}${byte}${byte}${byte}${byte}" "0x\\8\\7\\6\\5\\4\\3\\2\\1," data "${content}")
string(REGEX REPLACE "(0x[0-9a-f]+,){8}" "\\0\n        " data "${data}")

file(WRITE "${OUTPUT}" "#include <bit>\n#include <cstdint>\n#include <span>\n\n#include \"core/EmbeddedFiles.hpp\"\n\nnamespace haylen::core {\n\nstd::span<const std::uint8_t> EmbeddedFiles::${SYMBOL}() {\n    static_assert(std::endian::native == std::endian::little, \"The engine embeds its files as little-endian words.\");\n    static constexpr std::uint64_t kWords[${words}] = {\n        ${data}\n    };\n    return {reinterpret_cast<const std::uint8_t*>(kWords), ${size}};\n}\n\n}\n")
