#include "3d/physics/LentWheeledVehicleMotion3D.hpp"

#include <cstddef>
#include <utility>

#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

LentWheeledVehicleMotion3D::LentWheeledVehicleMotion3D(std::unique_ptr<WheeledVehicleMotion3D> lent) noexcept : motion(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
WheeledVehicleMotion3DClient LentWheeledVehicleMotion3D::lend(std::unique_ptr<WheeledVehicleMotion3D> motion) {
    auto* lent = new LentWheeledVehicleMotion3D(std::move(motion));
    return lent->getClient();
}

void LentWheeledVehicleMotion3D::setInput(const WheeledVehicleMotion3DClient::Input& value) {
    motion->setInput(ContractTypes3D::fromContract(value));
}

float LentWheeledVehicleMotion3D::getEngineRPM() noexcept {
    return motion->getEngineRPM();
}

std::int32_t LentWheeledVehicleMotion3D::getGear() noexcept {
    return motion->getGear();
}

void LentWheeledVehicleMotion3D::setGear(std::int32_t value) noexcept {
    motion->setGear(value);
}

WheeledVehicleMotion3DClient::WheelState LentWheeledVehicleMotion3D::getWheel(std::uint64_t index) noexcept {
    return ContractTypes3D::toContract(motion->getWheel(static_cast<std::size_t>(index)));
}

void LentWheeledVehicleMotion3D::release() noexcept {
    delete this;
}

} // namespace haylen::physics3d
