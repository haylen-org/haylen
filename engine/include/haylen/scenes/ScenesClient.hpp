// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `f7212282f1416871fe60f1bf952bc45b4e419cab9e67060cb20ed4684b7e7c4d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/scenes/Outcome.hpp"

namespace haylen::scenes {

// The client of the service `haylen.scenes.Scenes`, which calls the table of its provider. The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order.
class ScenesClient final {
  public:
    // How a change of the stack ended.
    struct Ended {
        Outcome outcome{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesScenesEnded toC(const Ended& value) noexcept {
            HaylenScenesScenesEnded result{};
            result.header.type = HAYLEN_SCENES_SCENES_ENDED_TYPE;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Ended fromC(const HaylenScenesScenesEnded& value) noexcept {
            Ended result;
            result.outcome = static_cast<Outcome>(value.outcome);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // How a change of the stack plays.
    struct Change {
        haylen::core::Variant parameters{};
        std::string_view transition{};
        float seconds{};
        std::string_view easing{};
        HaylenOwner owner{};
        HaylenCallback ended{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesScenesChange toC(const Change& value) {
            HaylenScenesScenesChange result{};
            result.header.type = HAYLEN_SCENES_SCENES_CHANGE_TYPE;
            result.header.next = value.next;
            result.parameters = haylen::core::ContractValues::toC(value.parameters);
            result.transition = haylen::core::ContractValues::toC(value.transition);
            result.seconds = value.seconds;
            result.easing = haylen::core::ContractValues::toC(value.easing);
            result.owner = value.owner;
            result.ended = value.ended;
            return result;
        }
        [[nodiscard]] static Change fromC(const HaylenScenesScenesChange& value) {
            Change result;
            result.parameters = haylen::core::ContractValues::fromC(value.parameters);
            result.transition = haylen::core::ContractValues::fromC(value.transition);
            result.seconds = value.seconds;
            result.easing = haylen::core::ContractValues::fromC(value.easing);
            result.owner = value.owner;
            result.ended = value.ended;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.scenes.Scenes";

    ScenesClient() = default;
    explicit ScenesClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesScenesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle push(std::string_view type, const ScenesClient::Change& options) const {
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->push(self, haylen::core::ContractValues::toC(type), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "push");
        return result;
    }

    [[nodiscard]] HaylenHandle replace(std::string_view type, const ScenesClient::Change& options) const {
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replace(self, haylen::core::ContractValues::toC(type), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "replace");
        return result;
    }

    void pop(const ScenesClient::Change& options) const {
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pop(self, &optionsValue, failure.getError());
        failure.check(code, kName, "pop");
    }

    [[nodiscard]] HaylenOwner getOwner(HaylenHandle scene) const {
        HaylenOwner result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOwner(self, scene, &result, failure.getError());
        failure.check(code, kName, "getOwner");
        return result;
    }

    [[nodiscard]] std::uint32_t getDepth() const noexcept {
        return table->getDepth(self);
    }

    [[nodiscard]] bool isTransitioning() const noexcept {
        return table->isTransitioning(self);
    }

  private:
    const HaylenScenesScenesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
