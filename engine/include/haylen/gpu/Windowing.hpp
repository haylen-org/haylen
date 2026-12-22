// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `61f01bf68cf885b74188033f3c1f43ddcd7d4185c6d9063b01e02a305d629110`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The window system that a context of OpenGL or OpenGL ES of a GPU device belongs to, whose handles a runtime that shares the context takes.
enum class Windowing : std::uint32_t {
    None,
    Wgl,
    Glx,
    Egl,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Windowing> : EnumTable<haylen::gpu::Windowing> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"wgl", Value::Wgl}, {"glx", Value::Glx}, {"egl", Value::Egl}}};
};

} // namespace haylen::core
