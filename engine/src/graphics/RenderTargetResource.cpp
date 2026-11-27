#include "graphics/RenderTargetResource.hpp"

#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

gpu::Device::Image RenderTargetResource::getColorAttachment(std::size_t index) const {
    return samples.empty() ? textures[index].getResource()->getImage() : samples[index].get();
}

gpu::Device::Image RenderTargetResource::getDepthAttachment() const {
    if (depth.isValid()) {
        return depth.get();
    }

    return depthTexture.isValid() ? depthTexture.getResource()->getImage() : gpu::Device::Image{};
}

} // namespace haylen::graphics
