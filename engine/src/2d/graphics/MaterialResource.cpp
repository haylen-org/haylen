#include "2d/graphics/MaterialResource.hpp"

#include "haylen/2d/graphics/Material.hpp"

#include <cstddef>
#include <span>

#include "2d/graphics/FrameStorage.hpp"

namespace haylen::graphics2d {

const std::string& MaterialResource::getProgram(std::size_t variant) {
    if (programsVersion != shader.getVersion()) {
        const std::string base = shader.getSourcePrograms().front();
        for (std::size_t index = 0; index < programs.size(); ++index) {
            programs[index] = shader.findVariant(base, Material::getFeatures(index)).value_or(base);
        }

        programsVersion = shader.getVersion();
    }

    return programs[variant];
}

void MaterialResource::pack(std::vector<std::uint8_t>& bytes) const {
    const std::size_t first = bytes.size();
    const std::size_t packed = first + graphics::ShaderValues::getPackedSize(shader);
    FrameStorage::reserveFor(bytes, packed);
    bytes.resize(packed, 0);
    values.pack(shader, std::as_writable_bytes(std::span(bytes).subspan(first)));
}

graphics::Texture MaterialResource::getTextureAt(int slot) const {
    return values.getTextureAt(shader, slot);
}

} // namespace haylen::graphics2d
