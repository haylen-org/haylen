#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CharacterMotion2D.hpp"
#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/2d/physics/StatePiece2D.hpp"
#include "haylen/2d/physics/WorldSettings2D.hpp"
#include "haylen/2d/physics/WorldStats2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/math/Ray2D.hpp"
#include "platform/BoundaryGuard.hpp"

namespace haylen::physics2d {

// Converts the values of 2D physics between the C++ API and the plugin contract `haylen.physics2d`, whose enums list their values in the order of the C++ enums. The lists of a value of the contract borrow the storage that the caller hands in, so a conversion allocates nothing.
class ContractTypes2D final {
  public:
    using ContactPoints = std::array<HaylenPhysics2DContactFilter2DContactPoint, ContactEvent2D::kMaxPoints>;
    using PartPoints = std::array<HaylenVec2, Simulation2D::kMaxPolygonPoints>;

    template <typename To, typename From> [[nodiscard]] static constexpr To toEnum(From value) noexcept {
        return static_cast<To>(static_cast<std::underlying_type_t<From>>(value));
    }

    // Returns a sink that converts each item of the contract and appends it to the list.
    template <typename Item, typename Value> [[nodiscard]] static HaylenSink appendTo(std::vector<Value>& list) noexcept {
        return {.write = &ContractTypes2D::append<Item, Value>, .user = &list};
    }

    // Returns a sink that appends the pieces of a saved state to the bytes.
    [[nodiscard]] static HaylenSink appendBytesTo(std::vector<std::byte>& bytes) noexcept;

    // Writes the bytes into a sink of the contract as one piece of a saved state.
    static void writeBytes(HaylenSink sink, std::span<const std::byte> bytes);

    // Runs a call of a plugin and throws `std::invalid_argument` with its reason when the plugin answers `invalid`, as the backends of the engine report a value they cannot take.
    template <typename Call> static auto asInvalidArgument(Call&& call) {
        try {
            return call();
        } catch (const core::ContractError& failure) {
            if (failure.getResult() == HAYLEN_RESULT_INVALID) {
                throw std::invalid_argument(failure.what());
            }

            throw;
        }
    }

    // Runs a call of a backend of the engine for a plugin and answers `invalid` with the reason of its `std::invalid_argument`.
    template <typename Call> static auto asInvalidResult(Call&& call) {
        try {
            return call();
        } catch (const std::invalid_argument& failure) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
        }
    }

    // Takes back a state that a part of a plugin wrote, such as the motion of a character or a helper of a world, from the front of the bytes and moves past it, or returns false for bytes that end first, which the part answers with `invalid`.
    template <typename Client> [[nodiscard]] static bool restoreFrom(const Client& client, std::span<const std::byte>& bytes) {
        std::uint64_t read = 0;
        try {
            read = client.restoreState(bytes);
        } catch (const core::ContractError& failure) {
            if (failure.getResult() != HAYLEN_RESULT_INVALID) {
                throw;
            }

            return false;
        }

        if (read > bytes.size()) {
            return false;
        }

        bytes = bytes.subspan(read);
        return true;
    }

    // Writes one item into a sink of the contract.
    template <typename Item> static void write(HaylenSink sink, const Item& item) {
        const auto converted = Item::toC(item);
        sink.write(sink.user, &converted);
    }

    [[nodiscard]] static Simulation2DClient::Settings toContract(const WorldSettings2D& value) noexcept;
    [[nodiscard]] static WorldSettings2D fromContract(const Simulation2DClient::Settings& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Stats toContract(const WorldStats2D& value) noexcept;
    [[nodiscard]] static WorldStats2D fromContract(const Simulation2DClient::Stats& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Transform toContract(const Body2D::Transform& value) noexcept;
    [[nodiscard]] static Body2D::Transform fromContract(const Simulation2DClient::Transform& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Events toContract(const Body2D::Events& value) noexcept;
    [[nodiscard]] static Body2D::Events fromContract(const Simulation2DClient::Events& value) noexcept;
    [[nodiscard]] static Simulation2DClient::MotionLocks toContract(const Body2D::MotionLocks& value) noexcept;
    [[nodiscard]] static Body2D::MotionLocks fromContract(const Simulation2DClient::MotionLocks& value) noexcept;
    [[nodiscard]] static Simulation2DClient::MassData toContract(const Body2D::MassData& value) noexcept;
    [[nodiscard]] static Body2D::MassData fromContract(const Simulation2DClient::MassData& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Material toContract(const Material2D& value) noexcept;
    [[nodiscard]] static Material2D fromContract(const Simulation2DClient::Material& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Filter toContract(const CollisionFilter2D& value) noexcept;
    [[nodiscard]] static CollisionFilter2D fromContract(const Simulation2DClient::Filter& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Load toContract(const Joint2D::Load& value) noexcept;
    [[nodiscard]] static Joint2D::Load fromContract(const Simulation2DClient::Load& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Spring toContract(const Joint2D::Spring& value) noexcept;
    [[nodiscard]] static Joint2D::Spring fromContract(const Simulation2DClient::Spring& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Motor toContract(const Joint2D::Motor& value) noexcept;
    [[nodiscard]] static Joint2D::Motor fromContract(const Simulation2DClient::Motor& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Break toContract(const Simulation2D::Break& value) noexcept;
    [[nodiscard]] static Simulation2D::Break fromContract(const Simulation2DClient::Break& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Move toContract(const Simulation2D::Move& value) noexcept;
    [[nodiscard]] static Simulation2D::Move fromContract(const Simulation2DClient::Move& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Hit toContract(const Simulation2D::Hit& value) noexcept;
    [[nodiscard]] static Simulation2D::Hit fromContract(const Simulation2DClient::Hit& value) noexcept;
    [[nodiscard]] static Simulation2D::BodyId fromContract(const Simulation2DClient::BodyEntry& value) noexcept;
    [[nodiscard]] static Simulation2D::JointId fromContract(const Simulation2DClient::JointEntry& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Nearby toContract(const Simulation2D::Nearby& value) noexcept;
    [[nodiscard]] static Simulation2D::Nearby fromContract(const Simulation2DClient::Nearby& value) noexcept;
    [[nodiscard]] static Simulation2DClient::Ray toContract(const math::Ray2D& value) noexcept;
    [[nodiscard]] static math::Ray2D fromContract(const Simulation2DClient::Ray& value) noexcept;
    [[nodiscard]] static Simulation2DClient::QueryFilter toContract(const Simulation2D::QueryFilter& value) noexcept;
    [[nodiscard]] static Simulation2D::QueryFilter fromContract(const Simulation2DClient::QueryFilter& value) noexcept;
    [[nodiscard]] static Simulation2DClient::CharacterOptions toContract(const Character2D::Options& value) noexcept;
    [[nodiscard]] static Character2D::Options fromContract(const Simulation2DClient::CharacterOptions& value) noexcept;
    [[nodiscard]] static ContactFilter2DClient::ContactMaterial toContract(const ContactListener2D::Settings& value) noexcept;
    [[nodiscard]] static ContactListener2D::Settings fromContract(const ContactFilter2DClient::ContactMaterial& value) noexcept;
    [[nodiscard]] static CharacterMotion2DClient::State toContract(const CharacterMotion2D::State& value) noexcept;
    [[nodiscard]] static CharacterMotion2D::State fromContract(const CharacterMotion2DClient::State& value) noexcept;
    [[nodiscard]] static CharacterMotion2DClient::Ground toContract(const CharacterMotion2D::Ground& value) noexcept;
    [[nodiscard]] static CharacterMotion2D::Ground fromContract(const CharacterMotion2DClient::Ground& value) noexcept;

    // The shape of the options and of a body shape travels as a handle of `haylen.physics2d.Shapes2D`, which the caller sets.
    [[nodiscard]] static Simulation2DClient::BodyOptions toContract(const Body2D::Options& value) noexcept;
    [[nodiscard]] static Body2D::Options fromContract(const Simulation2DClient::BodyOptions& value) noexcept;
    [[nodiscard]] static Simulation2DClient::BodyShape toContract(const Simulation2D::BodyShape& value) noexcept;
    [[nodiscard]] static Simulation2D::BodyShape fromContract(const Simulation2DClient::BodyShape& value) noexcept;

    [[nodiscard]] static Simulation2DClient::JointOptions toContract(Joint2D::Type type, Simulation2D::BodyId first, std::optional<Simulation2D::BodyId> second, const Joint2D::Options& value) noexcept;
    [[nodiscard]] static Joint2D::Options fromContract(const Simulation2DClient::JointOptions& value) noexcept;

    // The points of the contact borrow the storage.
    [[nodiscard]] static ContactFilter2DClient::Contact toContract(const Simulation2D::Contact& value, ContactPoints& points) noexcept;
    // Throws `std::invalid_argument` for a contact of more points than a contact holds.
    [[nodiscard]] static Simulation2D::Contact fromContract(const ContactFilter2DClient::Contact& value);

    // The points and normals of the part borrow the storage.
    [[nodiscard]] static Simulation2DClient::Part toContract(const Simulation2D::Part& value, PartPoints& points, PartPoints& normals) noexcept;
    // Throws `std::invalid_argument` for a part of more points than a part holds, or of normals that do not match its points.
    [[nodiscard]] static Simulation2D::Part fromContract(const Simulation2DClient::Part& value);

    // The points of the outline borrow the storage, which the conversion fills.
    [[nodiscard]] static Simulation2DClient::Outline toContract(const Body2D::Outline& value, std::vector<HaylenVec2>& points);
    [[nodiscard]] static Body2D::Outline fromContract(const Simulation2DClient::Outline& value);

  private:
    template <typename Item, typename Value> static void append(void* user, const void* item) noexcept {
        using CForm = decltype(Item::toC(std::declval<const Item&>()));
        // clang-format off
        platform::BoundaryGuard::run(__func__, [user, item] {
            const Item value = Item::fromC(*static_cast<const CForm*>(item));
            static_cast<std::vector<Value>*>(user)->push_back(ContractTypes2D::fromContract(value));
        });
        // clang-format on
    }

    static void appendBytes(void* user, const void* item) noexcept;
    [[nodiscard]] static std::optional<std::uint32_t> toChild(std::int32_t value) noexcept;
    [[nodiscard]] static std::int32_t fromChild(std::optional<std::uint32_t> value) noexcept;
    [[nodiscard]] static float toSpeed(std::optional<float> value) noexcept;
    [[nodiscard]] static std::optional<float> fromSpeed(float value) noexcept;
};

} // namespace haylen::physics2d
