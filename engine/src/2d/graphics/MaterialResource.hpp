#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics2d {

// The shader and the values behind a material handle. Values stay by name, so a reloaded shader takes the ones that still fit its uniforms, and the revision grows with every change so the renderer copies the values once per change.
struct MaterialResource {
    graphics::Shader shader;
    std::map<std::string, std::vector<float>, std::less<>> values;
    std::map<std::string, graphics::Texture, std::less<>> textures;
    std::uint32_t revision = 0;

    // The submission of the renderer that last kept the material alive until it ends.
    std::uint64_t retainEpoch = 0;

    // The names of the variants of `Material::kVariants` in the shader, which the version of the shader they were found for keeps until the shader takes new contents.
    std::array<std::string, 10> programs;
    std::uint32_t programsVersion = 0;

    // The name of a variant of `Material::kVariants` in the shader, found again once the shader took new contents.
    [[nodiscard]] const std::string& getProgram(std::size_t variant);

    // Appends the uniform blocks of the shader one after another, each at its size, with the values that fit their uniforms and zeros elsewhere.
    void pack(std::vector<std::uint8_t>& bytes) const;

    // Returns the texture set for a view slot of the shader, or an empty texture.
    [[nodiscard]] graphics::Texture getTextureAt(int slot) const;
};

} // namespace haylen::graphics2d
