#pragma once

#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/ContactListener3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d {

// The handler of contacts of a simulation that a plugin implements through `haylen.physics3d.ContactFilter3D`, such as the listeners of a world that a backend of a plugin hands to the built-in backend it wraps.
class ContractContactFilter3D final : public Simulation3D::ContactHandler {
  public:
    explicit ContractContactFilter3D(ContactFilter3DClient filter) noexcept : client(filter) {}

    [[nodiscard]] bool validate(Simulation3D::BodyId first, Simulation3D::BodyId second) override;
    void adjust(const Simulation3D::Event& contact, ContactListener3D::Settings& material) override;

  private:
    ContactFilter3DClient client;
};

} // namespace haylen::physics3d
