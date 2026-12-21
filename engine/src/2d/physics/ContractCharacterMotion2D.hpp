#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/2d/physics/CharacterMotion2D.hpp"
#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The motion of a character that the simulation of a plugin makes through `haylen.physics2d.CharacterMotion2D`, which releases the motion as it ends.
class ContractCharacterMotion2D final : public CharacterMotion2D {
  public:
    explicit ContractCharacterMotion2D(CharacterMotion2DClient motion) noexcept : client(motion) {}
    ~ContractCharacterMotion2D() override;

    ContractCharacterMotion2D(const ContractCharacterMotion2D&) = delete;
    ContractCharacterMotion2D& operator=(const ContractCharacterMotion2D&) = delete;

    [[nodiscard]] State move(math::Vec2 delta) override;
    [[nodiscard]] State setPosition(math::Vec2 value) override;
    [[nodiscard]] math::Vec2 clip(math::Vec2 velocity) const override;
    void leaveGround() override;
    [[nodiscard]] Ground getGround() const override;
    void configure(float maxSlopeAngle, float floorDistance) override;
    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    CharacterMotion2DClient client;
};

} // namespace haylen::physics2d
