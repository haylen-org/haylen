#pragma once

#include <array>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {

// The types of uniforms as shader packages and shader sources write them, such as `ivec2`.
class ShaderPackageUniformTypes final : public core::EnumTable<Shader::UniformType, ShaderPackageUniformTypes> {
  public:
    static constexpr std::array<Entry, 9> kNames{{
        {"float", Value::Float},
        {"vec2", Value::Vec2},
        {"vec3", Value::Vec3},
        {"vec4", Value::Vec4},
        {"int", Value::Int},
        {"ivec2", Value::IVec2},
        {"ivec3", Value::IVec3},
        {"ivec4", Value::IVec4},
        {"mat4", Value::Mat4},
    }};
};

} // namespace haylen::graphics
