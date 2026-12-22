// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `c9c58253814069b2c7769b03e24688b086d8590f0ba8f0eb06828664f8f3a609`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The shader language that a GPU device runs, which picks the code of a program in a shader package. Every language but `glsl300es` and `none` reads storage buffers.
enum class Language : std::uint32_t {
    None,
    MetalMacos,
    MetalIos,
    MetalIosSimulator,
    Hlsl5,
    Dxil,
    Glsl430,
    Glsl300es,
    Glsl310es,
    Wgsl,
    Spirv,
    Port,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Language> : EnumTable<haylen::gpu::Language> {
    static constexpr std::array<Entry, 12> kNames{{{"none", Value::None}, {"metalMacos", Value::MetalMacos}, {"metalIos", Value::MetalIos}, {"metalIosSimulator", Value::MetalIosSimulator}, {"hlsl5", Value::Hlsl5}, {"dxil", Value::Dxil}, {"glsl430", Value::Glsl430}, {"glsl300es", Value::Glsl300es}, {"glsl310es", Value::Glsl310es}, {"wgsl", Value::Wgsl}, {"spirv", Value::Spirv}, {"port", Value::Port}}};
};

} // namespace haylen::core
