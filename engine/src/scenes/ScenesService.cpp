#include "scenes/ScenesService.hpp"

#include <cmath>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TransitionEffect.hpp"

namespace haylen::scenes {

HaylenHandle ScenesService::push(std::string_view type, const ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options);
    std::shared_ptr<PluginScene> scene = makeScene(type);
    stack.push(scene, std::move(change));
    return scene->getHandle();
}

HaylenHandle ScenesService::replace(std::string_view type, const ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options);
    std::shared_ptr<PluginScene> scene = makeScene(type);
    stack.replace(scene, std::move(change));
    return scene->getHandle();
}

void ScenesService::pop(const ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options);
    stack.pop(std::move(change.transition), std::move(change.completion), std::move(change.owner));
}

HaylenOwner ScenesService::getOwner(HaylenHandle scene) {
    const std::weak_ptr<PluginScene>* found = made.find(scene);
    const std::shared_ptr<PluginScene> alive = found == nullptr ? nullptr : found->lock();
    if (!alive) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The scene {} left the stack and unloaded.", scene));
    }

    return alive->getOwner();
}

std::uint32_t ScenesService::getDepth() noexcept {
    return static_cast<std::uint32_t>(stack.size());
}

bool ScenesService::isTransitioning() noexcept {
    return stack.isTransitioning();
}

void ScenesService::forgetEnded() {
    made.removeIf([](const std::weak_ptr<PluginScene>& scene) { return scene.expired(); });
}

std::shared_ptr<PluginScene> ScenesService::makeScene(std::string_view type) {
    const std::optional<SceneTypeClient> found = types.find(type);
    if (!found) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("There is no type of scene named \"{}\". Add the type with \"SceneTypes.add\" first.", type));
    }

    // The scene knows its handle, so its place in the map comes first and holds the scene once it exists.
    const HaylenHandle id = made.add({});
    auto scene = std::make_shared<PluginScene>(std::string(type), *found, id, *lifetimes);
    *made.find(id) = scene;
    return scene;
}

// A transition with a duration draws the effect of its name, and a change without a name switches the scenes at once.
core::SceneManager::Transition ScenesService::toTransition(const ScenesClient::Change& options) const {
    if (!std::isfinite(options.seconds) || options.seconds < 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The seconds of a transition must be a finite number of 0 or more.");
    }

    core::SceneManager::Transition transition;
    if (options.transition.empty()) {
        if (options.seconds > 0.0F) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "A transition that lasts needs the name of its effect, such as \"fade\".");
        }

        return transition;
    }

    std::shared_ptr<core::TransitionEffect> effect = stack.makeEffect(options.transition, {});
    if (!effect) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("There is no transition effect named \"{}\". Use an effect of a renderer, such as \"fade\".", options.transition));
    }

    const core::EasingRegistry* curves = engine->findService<core::EasingRegistry>();
    try {
        transition.ease = (curves != nullptr ? *curves : standardCurves).resolve(options.easing);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }

    if (options.seconds > 0.0F) {
        transition.duration = options.seconds;
        transition.effect = std::move(effect);
    }

    return transition;
}

// The callback is held before anything else can fail, so a refused change releases it too, and its owner releases it when it ends before the change.
core::SceneManager::Completion ScenesService::toCompletion(const ScenesClient::Change& options) const {
    core::ContractCallback ended(options.ended);
    if (!ended.isPresent()) {
        return {};
    }

    const std::shared_ptr<core::ContractCallback> callback = lifetimes->releaseOnEnd(options.owner, std::move(ended));

    // clang-format off
    return [callback](const core::SceneManager::Result& result) {
        if (!callback->isPresent()) {
            return;
        }

        const std::string message = result.error ? result.error->getMessage() : std::string();
        const HaylenScenesScenesEnded arguments = ScenesClient::Ended::toC({.outcome = result.outcome, .message = message, .next = nullptr});
        callback->invoke(arguments.header);
    };
    // clang-format on
}

core::SceneManager::Options ScenesService::toOptions(const ScenesClient::Change& options) const {
    core::SceneManager::Completion completion = toCompletion(options);
    core::SceneManager::Options change{.transition = toTransition(options), .parameters = options.parameters};
    change.completion = std::move(completion);
    change.owner = lifetimes->toLifetime(options.owner);
    return change;
}

} // namespace haylen::scenes
