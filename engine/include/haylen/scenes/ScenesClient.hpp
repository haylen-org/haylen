// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `cb97fb1ff8d899a46c1237a2cba4337ac86df4e9eb7e0d6f9a138f1fe0593c51`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/scenes/Direction.hpp"
#include "haylen/scenes/LoadingViewClient.hpp"
#include "haylen/scenes/Outcome.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/State.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::scenes {

// The client of the service `haylen.scenes.Scenes`, which calls the table of its provider. The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order.
class ScenesClient final {
  public:
    // How a change of the stack ended.
    struct Ended {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_SCENES_ENDED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Scenes.Ended";

        Outcome outcome{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesScenesEnded toC(const Ended& value) noexcept {
            HaylenScenesScenesEnded result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_SCENES_SCENES_CHANGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Scenes.Change";

        haylen::core::Variant parameters{};
        std::string_view transition{};
        float seconds{};
        std::string_view easing{};
        TransitionClient custom{};
        bool inputDuringChange{};
        haylen::core::MotionReduction motionReduction{};
        HaylenOwner owner{};
        HaylenCallback ended{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesScenesChange toC(const Change& value) {
            HaylenScenesScenesChange result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.parameters = haylen::core::ContractValues::toC(value.parameters);
            result.transition = haylen::core::ContractValues::toC(value.transition);
            result.seconds = value.seconds;
            result.easing = haylen::core::ContractValues::toC(value.easing);
            result.custom = value.custom.getObject();
            result.inputDuringChange = value.inputDuringChange;
            result.motionReduction = static_cast<std::uint32_t>(value.motionReduction);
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
            result.custom = TransitionClient(value.custom);
            result.inputDuringChange = value.inputDuringChange;
            result.motionReduction = static_cast<haylen::core::MotionReduction>(value.motionReduction);
            result.owner = value.owner;
            result.ended = value.ended;
            result.next = value.header.next;
            return result;
        }
    };

    // How the next scene of a push or a replace loads, which a caller chains to its change. A change without it loads without a view, unloads a replaced scene before the load and fades no view.
    struct Loading {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_SCENES_LOADING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Scenes.Loading";

        LoadingViewClient view{};
        float delay{};
        float minimumTime{};
        float fadeOut{};
        bool unloadBeforeLoad{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesScenesLoading toC(const Loading& value) noexcept {
            HaylenScenesScenesLoading result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.view = value.view.getObject();
            result.delay = value.delay;
            result.minimumTime = value.minimumTime;
            result.fadeOut = value.fadeOut;
            result.unloadBeforeLoad = value.unloadBeforeLoad;
            return result;
        }
        [[nodiscard]] static Loading fromC(const HaylenScenesScenesLoading& value) noexcept {
            Loading result;
            result.view = LoadingViewClient(value.view);
            result.delay = value.delay;
            result.minimumTime = value.minimumTime;
            result.fadeOut = value.fadeOut;
            result.unloadBeforeLoad = value.unloadBeforeLoad;
            result.next = value.header.next;
            return result;
        }
    };

    // How an effect of a transition draws.
    struct EffectOptions {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_SCENES_EFFECT_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Scenes.EffectOptions";

        Direction direction{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesScenesEffectOptions toC(const EffectOptions& value) noexcept {
            HaylenScenesScenesEffectOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.direction = static_cast<std::uint32_t>(value.direction);
            result.color = haylen::core::ContractValues::toC(value.color);
            return result;
        }
        [[nodiscard]] static EffectOptions fromC(const HaylenScenesScenesEffectOptions& value) noexcept {
            EffectOptions result;
            result.direction = static_cast<Direction>(value.direction);
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.next = value.header.next;
            return result;
        }
    };

    // What a scene is and how far its load is.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_SCENES_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.Scenes.Description";

        HaylenHandle scene{};
        std::string_view name{};
        State state{};
        float progress{};
        std::string_view message{};
        bool takingInput{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesScenesDescription toC(const Description& value) noexcept {
            HaylenScenesScenesDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.scene = value.scene;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.state = static_cast<std::uint32_t>(value.state);
            result.progress = value.progress;
            result.message = haylen::core::ContractValues::toC(value.message);
            result.takingInput = value.takingInput;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenScenesScenesDescription& value) noexcept {
            Description result;
            result.scene = value.scene;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.state = static_cast<State>(value.state);
            result.progress = value.progress;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.takingInput = value.takingInput;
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
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<TransitionClient>(options.custom.getObject());
            haylen::core::ContractArguments::release(options.ended);
        });
        // clang-format on
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->push(self, haylen::core::ContractValues::toC(type), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "push");
        return result;
    }

    [[nodiscard]] HaylenHandle replace(std::string_view type, const ScenesClient::Change& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<TransitionClient>(options.custom.getObject());
            haylen::core::ContractArguments::release(options.ended);
        });
        // clang-format on
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->replace(self, haylen::core::ContractValues::toC(type), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "replace");
        return result;
    }

    void completeLoad(HaylenHandle scene) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->completeLoad(self, scene, failure.getError());
        failure.check(code, kName, "completeLoad");
    }

    void failLoad(HaylenHandle scene, std::string_view message) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->failLoad(self, scene, haylen::core::ContractValues::toC(message), failure.getError());
        failure.check(code, kName, "failLoad");
    }

    void setLoadProgress(HaylenHandle scene, float value, std::string_view message) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLoadProgress(self, scene, value, haylen::core::ContractValues::toC(message), failure.getError());
        failure.check(code, kName, "setLoadProgress");
    }

    void pop(const ScenesClient::Change& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<TransitionClient>(options.custom.getObject());
            haylen::core::ContractArguments::release(options.ended);
        });
        // clang-format on
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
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

    [[nodiscard]] std::uint64_t getTree(HaylenHandle scene, std::uint32_t dimension) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTree(self, scene, dimension, &result, failure.getError());
        failure.check(code, kName, "getTree");
        return result;
    }

    [[nodiscard]] std::uint32_t getDepth() const noexcept {
        return table->getDepth(self);
    }

    [[nodiscard]] bool isTransitioning() const noexcept {
        return table->isTransitioning(self);
    }

    void pushScene(SceneClient scene, const ScenesClient::Change& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<SceneClient>(scene.getObject());
            haylen::core::ContractArguments::release<TransitionClient>(options.custom.getObject());
            haylen::core::ContractArguments::release(options.ended);
        });
        // clang-format on
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->pushScene(self, scene.getObject(), &optionsValue, failure.getError());
        failure.check(code, kName, "pushScene");
    }

    void replaceScene(SceneClient scene, const ScenesClient::Change& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<SceneClient>(scene.getObject());
            haylen::core::ContractArguments::release<TransitionClient>(options.custom.getObject());
            haylen::core::ContractArguments::release(options.ended);
        });
        // clang-format on
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->replaceScene(self, scene.getObject(), &optionsValue, failure.getError());
        failure.check(code, kName, "replaceScene");
    }

    [[nodiscard]] SceneClient makeScene(std::string_view type) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeScene(self, haylen::core::ContractValues::toC(type), &result, failure.getError());
        failure.check(code, kName, "makeScene");
        failure.requireWhole<SceneClient>(result, kName, "makeScene");
        return SceneClient(result);
    }

    [[nodiscard]] SceneClient lendScene(HaylenHandle scene) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->lendScene(self, scene, &result, failure.getError());
        failure.check(code, kName, "lendScene");
        failure.requireWhole<SceneClient>(result, kName, "lendScene");
        return SceneClient(result);
    }

    [[nodiscard]] ScenesClient::Description describe(SceneClient scene) const {
        HaylenScenesScenesDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, scene.getObject(), &result, failure.getError());
        failure.check(code, kName, "describe");
        return ScenesClient::Description::fromC(result);
    }

    void popTo(std::uint32_t level, const ScenesClient::Change& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<TransitionClient>(options.custom.getObject());
            haylen::core::ContractArguments::release(options.ended);
        });
        // clang-format on
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->popTo(self, level, &optionsValue, failure.getError());
        failure.check(code, kName, "popTo");
    }

    void preload(SceneClient scene, const ScenesClient::Change& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<SceneClient>(scene.getObject());
            haylen::core::ContractArguments::release<TransitionClient>(options.custom.getObject());
            haylen::core::ContractArguments::release(options.ended);
        });
        // clang-format on
        const HaylenScenesScenesChange optionsValue = ScenesClient::Change::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->preload(self, scene.getObject(), &optionsValue, failure.getError());
        failure.check(code, kName, "preload");
    }

    void cancelPreload(SceneClient scene) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancelPreload(self, scene.getObject(), failure.getError());
        failure.check(code, kName, "cancelPreload");
    }

    [[nodiscard]] bool isPreloaded(SceneClient scene) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isPreloaded(self, scene.getObject(), &result, failure.getError());
        failure.check(code, kName, "isPreloaded");
        return result;
    }

    void clear() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, failure.getError());
        failure.check(code, kName, "clear");
    }

    [[nodiscard]] SceneClient getScene(std::uint32_t index) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getScene(self, index, &result, failure.getError());
        failure.check(code, kName, "getScene");
        return SceneClient(result);
    }

    [[nodiscard]] float getLoadingViewOpacity() const noexcept {
        return table->getLoadingViewOpacity(self);
    }

    [[nodiscard]] TransitionClient makeEffect(std::string_view name, const ScenesClient::EffectOptions& options) const {
        const HaylenScenesScenesEffectOptions optionsValue = ScenesClient::EffectOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeEffect(self, haylen::core::ContractValues::toC(name), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "makeEffect");
        return TransitionClient(result);
    }

  private:
    const HaylenScenesScenesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
