#include "2d/graphics/MaterialResource2D.hpp"

#include "haylen/2d/graphics/Material2D.hpp"

#include <cstddef>
#include <span>

#include "2d/graphics/FrameStorage2D.hpp"

namespace haylen::graphics2d {

const std::string& MaterialResource2D::getProgram(std::size_t variant) {
    if (programsVersion != shader.getVersion()) {
        const std::string base = shader.getSourcePrograms().front();
        for (std::size_t index = 0; index < programs.size(); ++index) {
            programs[index] = shader.findVariant(base, Material2D::getFeatures(index)).value_or(base);
        }

        programsVersion = shader.getVersion();
    }

    return programs[variant];
}

void MaterialResource2D::pack(std::vector<std::uint8_t>& bytes) const {
    const std::size_t first = bytes.size();
    const std::size_t packed = first + graphics::ShaderValues::getPackedSize(shader);
    FrameStorage2D::reserveFor(bytes, packed);
    bytes.resize(packed, 0);
    values.pack(shader, std::as_writable_bytes(std::span(bytes).subspan(first)));
}

graphics::Texture MaterialResource2D::getTextureAt(int slot) const {
    return values.getTextureAt(shader, slot);
}

} // namespace haylen::graphics2d
