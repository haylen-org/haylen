#include "haylen/graphics/TextureResource.hpp"

#include <format>
#include <stdexcept>

#include "graphics/SparseTexture.hpp"
#include "graphics/StreamedTexture.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics {

debug::ObjectCounter& TextureResource::textures = *new debug::ObjectCounter("Texture", debug::ObjectCounter::Kind::Native);
debug::ObjectCounter& TextureResource::targets = *new debug::ObjectCounter("RenderTarget", debug::ObjectCounter::Kind::Native);

void TextureResource::requireFilterable(std::string_view name) const {
    if (!filterable) {
        throw std::invalid_argument(std::format("{} is filtered, and this device samples the format \"{}\" only without filtering. Give it a texture in a format that the device filters, as its format support tells, such as \"rgba16Float\".", name, core::EnumNames<gpu::Device::PixelFormat>::name(format)));
    }
}

std::optional<TextureResource::Tiles> TextureResource::getTiles() const noexcept {
    const SparseTexture* sparse = streamed ? streamed->getSparse().get() : nullptr;
    if (sparse == nullptr || !sparse->shown) {
        return std::nullopt;
    }

    const TextureTiles::Grid& grid = sparse->getTiles().getGrid();
    return Tiles{.image = sparse->image.get(), .table = sparse->getTiles().getTable(), .columns = grid.columns, .rows = grid.rows, .width = grid.width, .height = grid.height};
}

} // namespace haylen::graphics
