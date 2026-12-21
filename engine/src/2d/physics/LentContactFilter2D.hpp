#pragma once

#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/2d/physics/ContactFilter2DProvider.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::physics2d {

// The handler of contacts of a world lent through `haylen.physics2d.ContactFilter2D` to the simulation of a plugin, which the world changes only between steps.
class LentContactFilter2D final : public ContactFilter2DProvider {
  public:
    explicit LentContactFilter2D(Simulation2D::ContactHandler& value) noexcept : handler(value) {}

    [[nodiscard]] bool validate(HaylenHandle first, HaylenHandle second) noexcept override;
    [[nodiscard]] ContactFilter2DClient::ContactMaterial adjust(const ContactFilter2DClient::Contact& contact, const ContactFilter2DClient::ContactMaterial& material) override;

  private:
    Simulation2D::ContactHandler& handler;
};

} // namespace haylen::physics2d
