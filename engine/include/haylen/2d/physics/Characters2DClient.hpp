// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `5f32165d1fd2db5e84bb0ca3fe5b8fdcb4c629d8b66e79209d3cc180ad68df5d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Characters2D`, which calls the table of its provider. The characters that walk through the 2D worlds, which plugins make and move, whoever made them: a plugin, a script or C++. A character is an upright capsule that moves by the displacements that a plugin asks for and slides along what it hits. It stands still on slopes it can climb, steps onto ledges, rides the bodies it stands on, pushes dynamic bodies and passes one-way platforms from their closed side. A kinematic body follows each character, so rays, sensors and other bodies meet it. A character that a plugin made goes when the plugin releases it, when its owner ends or when its world ends, and the handle of a character that is gone fails with `stale`. Its state joins the saved states and the state hash of its world.
class Characters2DClient final {
  public:
    // A character of a world.
    struct CharacterEntry {
        HaylenHandle character{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DCharacters2DCharacterEntry toC(const CharacterEntry& value) noexcept {
            HaylenPhysics2DCharacters2DCharacterEntry result{};
            result.header.type = HAYLEN_PHYSICS2D_CHARACTERS2D_CHARACTER_ENTRY_TYPE;
            result.header.next = value.next;
            result.character = value.character;
            return result;
        }
        [[nodiscard]] static CharacterEntry fromC(const HaylenPhysics2DCharacters2DCharacterEntry& value) noexcept {
            CharacterEntry result;
            result.character = value.character;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Characters2D";

    Characters2DClient() = default;
    explicit Characters2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DCharacters2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Simulation2DClient::CharacterOptions getDefaultOptions() const noexcept {
        HaylenPhysics2DSimulation2DCharacterOptions result{};
        table->getDefaultOptions(self, &result);
        return Simulation2DClient::CharacterOptions::fromC(result);
    }

    [[nodiscard]] HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) const {
        const HaylenPhysics2DSimulation2DCharacterOptions optionsValue = Simulation2DClient::CharacterOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle character) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, character, failure.getError());
        failure.check(code, kName, "release");
    }

    void listCharacters(HaylenHandle world, HaylenSink characters) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listCharacters(self, world, characters, failure.getError());
        failure.check(code, kName, "listCharacters");
    }

    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findOfBody(self, world, body, &result, failure.getError());
        failure.check(code, kName, "findOfBody");
        return result;
    }

    [[nodiscard]] haylen::math::Vec2 move(HaylenHandle character, haylen::math::Vec2 delta) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->move(self, character, haylen::core::ContractValues::toC(delta), &result, failure.getError());
        failure.check(code, kName, "move");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::math::Vec2 clip(HaylenHandle character, haylen::math::Vec2 velocity) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clip(self, character, haylen::core::ContractValues::toC(velocity), &result, failure.getError());
        failure.check(code, kName, "clip");
        return haylen::core::ContractValues::fromC(result);
    }

    void dropThrough(HaylenHandle character, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->dropThrough(self, character, seconds, failure.getError());
        failure.check(code, kName, "dropThrough");
    }

    void setPosition(HaylenHandle character, haylen::math::Vec2 position) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPosition(self, character, haylen::core::ContractValues::toC(position), failure.getError());
        failure.check(code, kName, "setPosition");
    }

    [[nodiscard]] CharacterMotion2DClient::State getState(HaylenHandle character) const {
        HaylenPhysics2DCharacterMotion2DState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, character, &result, failure.getError());
        failure.check(code, kName, "getState");
        return CharacterMotion2DClient::State::fromC(result);
    }

    [[nodiscard]] CharacterMotion2DClient::Ground getGround(HaylenHandle character) const {
        HaylenPhysics2DCharacterMotion2DGround result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGround(self, character, &result, failure.getError());
        failure.check(code, kName, "getGround");
        return CharacterMotion2DClient::Ground::fromC(result);
    }

    [[nodiscard]] HaylenHandle getBody(HaylenHandle character) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBody(self, character, &result, failure.getError());
        failure.check(code, kName, "getBody");
        return result;
    }

    void configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) const {
        const HaylenPhysics2DCharacterMotion2DOptions optionsValue = CharacterMotion2DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->configure(self, character, &optionsValue, failure.getError());
        failure.check(code, kName, "configure");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle character) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, character, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

  private:
    const HaylenPhysics2DCharacters2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
