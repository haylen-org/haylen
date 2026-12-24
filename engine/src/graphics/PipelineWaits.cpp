#include "haylen/graphics/PipelineWaits.hpp"

#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

PipelineWaits::PipelineWaits(Device& graphics) noexcept : device(graphics) {}

void PipelineWaits::setPatient(bool value) noexcept {
    patient = value;
}

core::SerialQueue* PipelineWaits::getQueue() const noexcept {
    return patient ? &device.getPipelineQueue() : nullptr;
}

bool PipelineWaits::serves(gpu::Device::Pipeline kept) const {
    return kept.isValid() && (patient || device.getGpu().getPipelineState(kept) == gpu::Device::PipelineState::Ready);
}

bool PipelineWaits::waitsFor(gpu::Device::Pipeline pipeline) {
    if (device.getGpu().getPipelineState(pipeline) != gpu::Device::PipelineState::Compiling) {
        return false;
    }

    add();
    return true;
}

void PipelineWaits::add() noexcept {
    ++count;
}

std::size_t PipelineWaits::getCount() const noexcept {
    return count;
}

void PipelineWaits::restore(std::size_t value) noexcept {
    count = value;
}

} // namespace haylen::graphics
