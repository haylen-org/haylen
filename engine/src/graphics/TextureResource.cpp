#include "haylen/graphics/TextureResource.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics {

debug::ObjectCounter& TextureResource::textures = *new debug::ObjectCounter("Texture", debug::ObjectCounter::Kind::Native);
debug::ObjectCounter& TextureResource::targets = *new debug::ObjectCounter("RenderTarget", debug::ObjectCounter::Kind::Native);

void TextureResource::requireFilterable(std::string_view name) const {
    if (!filterable) {
        throw std::invalid_argument(std::format("{} is filtered, and this device samples the format \"{}\" only without filtering. Give it a texture in a format that the device filters, as its format support tells, such as \"rgba16Float\".", name, core::EnumNames<gpu::Device::PixelFormat>::name(format)));
    }
}

} // namespace haylen::graphics
