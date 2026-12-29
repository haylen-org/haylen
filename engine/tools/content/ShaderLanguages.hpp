#pragma once

#include <array>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Language.hpp"

namespace haylen::tools::content {

// The names that the shader compiler gives the languages of a shader package, which the tooling names them by.
struct ShaderLanguages final : core::EnumTable<gpu::Language, ShaderLanguages> {
    static constexpr std::array<Entry, 11> kNames{{{"msl-macos", Value::MetalMacos}, {"msl-ios", Value::MetalIos}, {"msl-ios-simulator", Value::MetalIosSimulator}, {"hlsl5", Value::Hlsl5}, {"dxil", Value::Dxil}, {"glsl430", Value::Glsl430}, {"glsl300es", Value::Glsl300es}, {"glsl310es", Value::Glsl310es}, {"wgsl", Value::Wgsl}, {"spirv", Value::Spirv}, {"port", Value::Port}}};
};

} // namespace haylen::tools::content
