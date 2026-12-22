#include "3d/physics/ContractWheeledVehicleMotion3D.hpp"

#include "3d/physics/ContractTypes3D.hpp"

namespace haylen::physics3d {

ContractWheeledVehicleMotion3D::~ContractWheeledVehicleMotion3D() {
    client.release();
}

void ContractWheeledVehicleMotion3D::setInput(const WheeledVehicle3D::Input& value) {
    client.setInput(ContractTypes3D::toContract(value));
}

float ContractWheeledVehicleMotion3D::getEngineRPM() const {
    return client.getEngineRPM();
}

int ContractWheeledVehicleMotion3D::getGear() const {
    return client.getGear();
}

void ContractWheeledVehicleMotion3D::setGear(int value) {
    client.setGear(value);
}

VehicleWheelState3D ContractWheeledVehicleMotion3D::getWheel(std::size_t index) const {
    return ContractTypes3D::fromContract(client.getWheel(index));
}

} // namespace haylen::physics3d
