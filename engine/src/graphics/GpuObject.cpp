#include "haylen/graphics/GpuObject.hpp"

#include "graphics/ResourceGraveyard.hpp"

namespace haylen::graphics {

template <typename Handle> GpuObject<Handle>::~GpuObject() {
    reset();
}

template <typename Handle> void GpuObject<Handle>::reset() noexcept {
    if (handle.isValid()) {
        if (const std::shared_ptr<ResourceGraveyard> owner = graveyard.lock()) {
            owner->bury(handle);
        }
    }

    handle = {};
    graveyard.reset();
}

template class GpuObject<gpu::Device::Image>;
template class GpuObject<gpu::Device::Buffer>;
template class GpuObject<gpu::Device::Program>;
template class GpuObject<gpu::Device::Pipeline>;
template class GpuObject<gpu::Device::Sampler>;
template class GpuObject<gpu::Device::QuerySet>;

} // namespace haylen::graphics
