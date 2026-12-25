#include "2d/physics/LentCharacterMotion2D.hpp"

#include <utility>

#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Shapes2DService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Fnv1a.hpp"

namespace haylen::physics2d {

LentCharacterMotion2D::LentCharacterMotion2D(std::unique_ptr<CharacterMotion2D> lent, Shapes2DService& lender) noexcept : motion(std::move(lent)), shapes(lender) {}

// The receiver owns the lent object from here on and ends it with `release`.
CharacterMotion2DClient LentCharacterMotion2D::lend(std::unique_ptr<CharacterMotion2D> motion, Shapes2DService& shapes) {
    auto* lent = new LentCharacterMotion2D(std::move(motion), shapes);
    return lent->getClient();
}

CharacterMotion2DClient::State LentCharacterMotion2D::move(math::Vec2 delta) noexcept {
    return ContractTypes2D::toContract(motion->move(delta));
}

CharacterMotion2DClient::State LentCharacterMotion2D::setPosition(math::Vec2 value) noexcept {
    return ContractTypes2D::toContract(motion->setPosition(value));
}

bool LentCharacterMotion2D::setShape(HaylenHandle shape, CharacterMotion2DClient::Fit fit) {
    const std::shared_ptr<const CollisionShape2D> next = shapes.require(shape);
    return core::ContractError::asInvalidResult([this, &next, fit] { return motion->setShape(next, ContractTypes2D::toEnum<CharacterMotion2D::Fit>(fit)); });
}

math::Vec2 LentCharacterMotion2D::clip(math::Vec2 velocity) noexcept {
    return motion->clip(velocity);
}

void LentCharacterMotion2D::leaveGround() noexcept {
    motion->leaveGround();
}

CharacterMotion2DClient::Ground LentCharacterMotion2D::getGround() noexcept {
    return ContractTypes2D::toContract(motion->getGround());
}

void LentCharacterMotion2D::configure(const CharacterMotion2DClient::Options& options) {
    motion->configure(options.maxSlopeAngle, options.floorDistance);
}

// The bytes of the motion are kept between saves, so a save of a world that saves often allocates nothing once they fit.
void LentCharacterMotion2D::saveState(HaylenSink bytes) noexcept {
    saved.clear();
    motion->saveState(saved);
    ContractTypes2D::writeBytes(bytes, saved);
}

std::uint64_t LentCharacterMotion2D::restoreState(std::span<const std::byte> state) {
    std::span<const std::byte> rest = state;
    if (!motion->restoreState(rest)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The saved state ends before the state of the motion of the character.");
    }

    return state.size() - rest.size();
}

std::uint64_t LentCharacterMotion2D::hashState(std::uint64_t hash) noexcept {
    core::Fnv1a<std::uint64_t> mixed(hash);
    motion->hashState(mixed);
    return mixed.getValue();
}

void LentCharacterMotion2D::release() noexcept {
    delete this;
}

} // namespace haylen::physics2d
