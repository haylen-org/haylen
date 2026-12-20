#include "plugins/ScenesService.hpp"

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

namespace haylen::plugins {

HaylenHandle ScenesService::push(std::string_view type, const scenes::ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options);
    std::shared_ptr<PluginScene> scene = makeScene(type);
    stack.push(scene, std::move(change));
    return scene->getHandle();
}

HaylenHandle ScenesService::replace(std::string_view type, const scenes::ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options);
    std::shared_ptr<PluginScene> scene = makeScene(type);
    stack.replace(scene, std::move(change));
    return scene->getHandle();
}

void ScenesService::pop(const scenes::ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options);
    stack.pop(std::move(change.transition), std::move(change.completion));
}

HaylenOwner ScenesService::getOwner(HaylenHandle scene) {
    const auto found = made.find(scene);
    const std::shared_ptr<PluginScene> alive = found == made.end() ? nullptr : found->second.lock();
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
    std::erase_if(made, [](const auto& entry) { return entry.second.expired(); });
}

std::shared_ptr<PluginScene> ScenesService::makeScene(std::string_view type) {
    const std::optional<scenes::SceneTypeClient> found = types.find(type);
    if (!found) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("There is no type of scene named \"{}\". Add the type with \"SceneTypes.add\" first.", type));
    }

    const HaylenHandle id = next++;
    auto scene = std::make_shared<PluginScene>(std::string(type), *found, id, *lifetimes);
    made.emplace(id, scene);
    return scene;
}

// A transition with a duration draws the effect of its name, and a change without a name switches the scenes at once.
core::SceneManager::Transition ScenesService::toTransition(const scenes::ScenesClient::Change& options) const {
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
core::SceneManager::Completion ScenesService::toCompletion(const scenes::ScenesClient::Change& options) const {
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
        const HaylenScenesScenesEnded arguments = scenes::ScenesClient::Ended::toC({.outcome = result.outcome, .message = message, .next = nullptr});
        callback->invoke(arguments.header);
    };
    // clang-format on
}

core::SceneManager::Options ScenesService::toOptions(const scenes::ScenesClient::Change& options) const {
    core::SceneManager::Completion completion = toCompletion(options);
    core::SceneManager::Options change{.transition = toTransition(options), .parameters = options.parameters};
    change.completion = std::move(completion);
    return change;
}

} // namespace haylen::plugins
