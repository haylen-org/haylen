#include "3d/physics/LentTrackedVehicleMotion3D.hpp"

#include <cstddef>
#include <utility>

#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

LentTrackedVehicleMotion3D::LentTrackedVehicleMotion3D(std::unique_ptr<TrackedVehicleMotion3D> lent) noexcept : motion(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
TrackedVehicleMotion3DClient LentTrackedVehicleMotion3D::lend(std::unique_ptr<TrackedVehicleMotion3D> motion) {
    auto* lent = new LentTrackedVehicleMotion3D(std::move(motion));
    return lent->getClient();
}

void LentTrackedVehicleMotion3D::setInput(const TrackedVehicleMotion3DClient::Input& value) {
    motion->setInput(ContractTypes3D::fromContract(value));
}

float LentTrackedVehicleMotion3D::getEngineRPM() noexcept {
    return motion->getEngineRPM();
}

std::int32_t LentTrackedVehicleMotion3D::getGear() noexcept {
    return motion->getGear();
}

void LentTrackedVehicleMotion3D::setGear(std::int32_t value) noexcept {
    motion->setGear(value);
}

WheeledVehicleMotion3DClient::WheelState LentTrackedVehicleMotion3D::getWheel(std::uint64_t index) noexcept {
    return ContractTypes3D::toContract(motion->getWheel(static_cast<std::size_t>(index)));
}

void LentTrackedVehicleMotion3D::release() noexcept {
    delete this;
}

} // namespace haylen::physics3d
