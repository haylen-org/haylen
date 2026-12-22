#include "3d/physics/ContractTrackedVehicleMotion3D.hpp"

#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

ContractTrackedVehicleMotion3D::~ContractTrackedVehicleMotion3D() {
    client.release();
}

void ContractTrackedVehicleMotion3D::setInput(const TrackedVehicle3D::Input& value) {
    client.setInput(ContractTypes3D::toContract(value));
}

float ContractTrackedVehicleMotion3D::getEngineRPM() const {
    return client.getEngineRPM();
}

int ContractTrackedVehicleMotion3D::getGear() const {
    return client.getGear();
}

void ContractTrackedVehicleMotion3D::setGear(int value) {
    client.setGear(value);
}

VehicleWheelState3D ContractTrackedVehicleMotion3D::getWheel(std::size_t index) const {
    return ContractTypes3D::fromContract(client.getWheel(index));
}

} // namespace haylen::physics3d
