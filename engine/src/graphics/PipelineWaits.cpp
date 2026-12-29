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
    return kept.isValid() && (patient || device.getGpu().getPipelineState(kept) != gpu::Device::PipelineState::Compiling);
}

bool PipelineWaits::leavesOut(gpu::Device::Pipeline pipeline) {
    const gpu::Device::PipelineState progress = device.getGpu().getPipelineState(pipeline);
    if (progress != gpu::Device::PipelineState::Compiling) {
        return progress == gpu::Device::PipelineState::Failed;
    }

    waited = true;
    add();
    return true;
}

void PipelineWaits::add() noexcept {
    ++leftOut;
    count += patient ? 1U : 0U;
}

std::size_t PipelineWaits::getCount() const noexcept {
    return count;
}

std::size_t PipelineWaits::getLeftOut() const noexcept {
    return leftOut;
}

bool PipelineWaits::hasWaited() const noexcept {
    return waited;
}

void PipelineWaits::beginFrame() noexcept {
    count = 0;
    leftOut = 0;
    patient = true;
}

void PipelineWaits::restore(std::size_t value) noexcept {
    count = value;
}

} // namespace haylen::graphics
