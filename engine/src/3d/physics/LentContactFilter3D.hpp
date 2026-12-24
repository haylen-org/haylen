#pragma once

#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/ContactFilter3DProvider.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::physics3d {

// The handler of contacts of a world lent through `haylen.physics3d.ContactFilter3D` to the simulation of a plugin, which the world changes only between steps.
class LentContactFilter3D final : public ContactFilter3DProvider {
  public:
    explicit LentContactFilter3D(Simulation3D::ContactHandler& value) noexcept : handler(value) {}

    [[nodiscard]] bool validate(HaylenHandle first, HaylenHandle second) noexcept override;
    [[nodiscard]] ContactFilter3DClient::ContactMaterial adjust(const ContactFilter3DClient::Contact& contact, const ContactFilter3DClient::ContactMaterial& material) override;

  private:
    Simulation3D::ContactHandler& handler;
};

} // namespace haylen::physics3d
