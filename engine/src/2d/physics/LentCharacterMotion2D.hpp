#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/2d/physics/CharacterMotion2D.hpp"
#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/CharacterMotion2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class Shapes2DService;

// The motion of a character of a backend of the engine lent through `haylen.physics2d.CharacterMotion2D`, such as the motion of the built-in backend that a backend of a plugin wraps, which keeps the motion until the receiver releases it.
class LentCharacterMotion2D final : public CharacterMotion2DProvider {
  public:
    // Lends the motion and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static CharacterMotion2DClient lend(std::unique_ptr<CharacterMotion2D> motion, Shapes2DService& shapes);

    [[nodiscard]] CharacterMotion2DClient::State move(math::Vec2 delta) noexcept override;
    [[nodiscard]] CharacterMotion2DClient::State setPosition(math::Vec2 value) noexcept override;
    [[nodiscard]] bool setShape(HaylenHandle shape, CharacterMotion2DClient::Fit fit) override;
    [[nodiscard]] math::Vec2 clip(math::Vec2 velocity) noexcept override;
    void leaveGround() noexcept override;
    [[nodiscard]] CharacterMotion2DClient::Ground getGround() noexcept override;
    void configure(const CharacterMotion2DClient::Options& options) override;
    void saveState(HaylenSink bytes) noexcept override;
    [[nodiscard]] std::uint64_t restoreState(std::span<const std::byte> state) override;
    [[nodiscard]] std::uint64_t hashState(std::uint64_t hash) noexcept override;
    void release() noexcept override;

  private:
    LentCharacterMotion2D(std::unique_ptr<CharacterMotion2D> lent, Shapes2DService& lender) noexcept;

    std::unique_ptr<CharacterMotion2D> motion;
    Shapes2DService& shapes;
    std::vector<std::byte> saved;
};

} // namespace haylen::physics2d
