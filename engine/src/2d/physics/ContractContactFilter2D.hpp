#pragma once

#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"

namespace haylen::physics2d {

// The handler of contacts of a simulation that a plugin implements through `haylen.physics2d.ContactFilter2D`, such as the listeners of a world that a backend of a plugin hands to the built-in backend it wraps.
class ContractContactFilter2D final : public Simulation2D::ContactHandler {
  public:
    explicit ContractContactFilter2D(ContactFilter2DClient filter) noexcept : client(filter) {}

    [[nodiscard]] bool validate(Simulation2D::BodyId first, Simulation2D::BodyId second) override;
    void adjust(const Simulation2D::Contact& contact, ContactListener2D::Settings& material) override;

  private:
    ContactFilter2DClient client;
};

} // namespace haylen::physics2d
