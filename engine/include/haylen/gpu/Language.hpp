// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `2aac83d8b101e2e3ddecc65530412adadf2a9a87432ff4cd191c99751f1a7d71`.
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
    static constexpr std::array<Entry, 11> kNames{{{"none", Value::None}, {"metalMacos", Value::MetalMacos}, {"metalIos", Value::MetalIos}, {"metalIosSimulator", Value::MetalIosSimulator}, {"hlsl5", Value::Hlsl5}, {"glsl430", Value::Glsl430}, {"glsl300es", Value::Glsl300es}, {"glsl310es", Value::Glsl310es}, {"wgsl", Value::Wgsl}, {"spirv", Value::Spirv}, {"port", Value::Port}}};
};

} // namespace haylen::core
