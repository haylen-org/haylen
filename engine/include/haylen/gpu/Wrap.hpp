// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `bb1f124d54f2f01bdca7436174adb54abd12be6d48682931bda1600373198b9f`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// How a sampler reads coordinates outside the image.
enum class Wrap : std::uint32_t {
    Clamp,
    Repeat,
    Mirror,
    Border,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Wrap> : EnumTable<haylen::gpu::Wrap> {
    static constexpr std::array<Entry, 4> kNames{{{"clamp", Value::Clamp}, {"repeat", Value::Repeat}, {"mirror", Value::Mirror}, {"border", Value::Border}}};
};

} // namespace haylen::core
