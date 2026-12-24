// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `994a8ed79ed172d8dc875c2d0fb8738a8091e453aaefadedd253911abadbcf6e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What the handle of an image that something outside the device owns names.
enum class ExternalImageKind : std::uint32_t {
    Texture,
    Cube,
    Framebuffer,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::ExternalImageKind> : EnumTable<haylen::gpu::ExternalImageKind> {
    static constexpr std::array<Entry, 3> kNames{{{"texture", Value::Texture}, {"cube", Value::Cube}, {"framebuffer", Value::Framebuffer}}};
};

} // namespace haylen::core
