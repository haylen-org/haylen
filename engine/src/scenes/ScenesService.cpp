#include "scenes/ScenesService.hpp"

#include <cmath>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/scenes/LoadingViewClient.hpp"
#include "haylen/scenes/LoadingViewObject.hpp"
#include "haylen/scenes/SceneObject.hpp"
#include "haylen/scenes/TransitionObject.hpp"
#include "nodes/NodeKeys.hpp"
#include "scenes/ContractLoadingView.hpp"

namespace haylen::scenes {

HaylenHandle ScenesService::push(std::string_view type, const ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options, take(options));
    std::shared_ptr<PluginScene> scene = makePluginScene(type);
    stack.push(scene, std::move(change));
    return scene->getHandle();
}

HaylenHandle ScenesService::replace(std::string_view type, const ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options, take(options));
    std::shared_ptr<PluginScene> scene = makePluginScene(type);
    stack.replace(scene, std::move(change));
    return scene->getHandle();
}

void ScenesService::completeLoad(HaylenHandle scene) {
    requireMade(scene)->completeLoad();
}

void ScenesService::failLoad(HaylenHandle scene, std::string_view message) {
    requireMade(scene)->failLoad(message);
}

void ScenesService::setLoadProgress(HaylenHandle scene, float value, std::string_view message) {
    requireMade(scene)->setLoadProgress(value, message);
}

void ScenesService::pop(const ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options, take(options));
    stack.pop(std::move(change.transition), std::move(change.completion), std::move(change.owner));
}

HaylenOwner ScenesService::getOwner(HaylenHandle scene) {
    return requireMade(scene)->getOwner();
}

// A scene owns its world from the start of its load, so a scene that a change just asked for has none yet.
std::uint64_t ScenesService::getTree(HaylenHandle scene, std::uint32_t dimension) {
    const std::shared_ptr<PluginScene> alive = scene == 0 ? nullptr : requireMade(scene);
    const core::Scene* shown = scene == 0 ? stack.getTop() : alive.get();
    if (shown == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The stack holds no scene, so there is no world of a scene. Push a scene first, or make a world with \"Worlds.create\".");
    }

    if (!shown->hasWorld()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The scene has no world yet, which it owns from the start of its load until it unloads, in an app that keeps the plugin \"haylen.nodes\".");
    }

    return nodes::NodeKeys::getTree(*shown->getWorld(), dimension);
}

std::uint32_t ScenesService::getDepth() noexcept {
    return static_cast<std::uint32_t>(stack.size());
}

bool ScenesService::isTransitioning() noexcept {
    return stack.isTransitioning();
}

void ScenesService::pushScene(SceneClient scene, const ScenesClient::Change& options) {
    std::shared_ptr<core::Scene> taken = takeScene(scene);
    Lent lent = take(options);
    lent.missing = !scene.isPresent();
    lent.foreign = !taken && !lent.missing;
    core::SceneManager::Options change = toOptions(options, std::move(lent));
    stack.push(std::move(taken), std::move(change));
}

void ScenesService::replaceScene(SceneClient scene, const ScenesClient::Change& options) {
    std::shared_ptr<core::Scene> taken = takeScene(scene);
    Lent lent = take(options);
    lent.missing = !scene.isPresent();
    lent.foreign = !taken && !lent.missing;
    core::SceneManager::Options change = toOptions(options, std::move(lent));
    stack.replace(std::move(taken), std::move(change));
}

SceneClient ScenesService::makeScene(std::string_view type) {
    return SceneObject::lend(makePluginScene(type), lentScenes);
}

SceneClient ScenesService::lendScene(HaylenHandle scene) {
    return SceneObject::lend(requireMade(scene), lentScenes);
}

ScenesClient::Description ScenesService::describe(SceneClient scene) {
    const std::shared_ptr<core::Scene> described = requireScene(scene);
    const auto* plugin = dynamic_cast<const PluginScene*>(described.get());
    core::SceneLoad::Progress progress = described->getLoadProgress();
    describedName = described->getName();
    describedMessage = std::move(progress.message);
    return {.scene = plugin == nullptr ? 0 : plugin->getHandle(), .name = describedName, .state = described->getState(), .progress = progress.value, .message = describedMessage, .takingInput = stack.isTakingInput(*described), .next = nullptr};
}

void ScenesService::popTo(std::uint32_t level, const ScenesClient::Change& options) {
    core::SceneManager::Options change = toOptions(options, take(options));
    stack.popTo(level, std::move(change.transition), std::move(change.completion), std::move(change.owner));
}

// A preload takes the parameters, the owner and the callback of the change, and lets go of its transition and its loading view.
void ScenesService::preload(SceneClient scene, const ScenesClient::Change& options) {
    std::shared_ptr<core::Scene> taken = takeScene(scene);
    Lent lent = take(options);
    lent.missing = !scene.isPresent();
    lent.foreign = !taken && !lent.missing;
    core::SceneManager::Options change = toOptions(options, std::move(lent));
    stack.preload(std::move(taken), std::move(change.parameters), std::move(change.completion), std::move(change.owner));
}

void ScenesService::cancelPreload(SceneClient scene) {
    const std::shared_ptr<core::Scene> preloaded = requireScene(scene);
    if (!stack.isPreloaded(*preloaded)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The scene is not preloaded, or a change took it already.");
    }

    stack.cancelPreload(*preloaded);
}

bool ScenesService::isPreloaded(SceneClient scene) {
    return stack.isPreloaded(*requireScene(scene));
}

void ScenesService::clear() {
    stack.clear();
}

SceneClient ScenesService::getScene(std::uint32_t index) {
    if (index >= stack.size()) {
        return {};
    }

    const std::shared_ptr<core::Scene>& scene = *std::next(stack.begin(), static_cast<std::ptrdiff_t>(index));
    return SceneObject::lend(scene, lentScenes);
}

float ScenesService::getLoadingViewOpacity() noexcept {
    return stack.getLoadingViewOpacity();
}

TransitionClient ScenesService::makeEffect(std::string_view name, const ScenesClient::EffectOptions& options) {
    std::shared_ptr<core::TransitionEffect> effect = stack.makeEffect(name, {.direction = options.direction, .color = options.color});
    if (!effect) {
        return {};
    }

    return TransitionObject::lend(*engine, std::move(effect), {});
}

void ScenesService::forgetEnded() {
    made.removeIf([](const std::weak_ptr<PluginScene>& scene) { return scene.expired(); });
}

std::shared_ptr<PluginScene> ScenesService::requireMade(HaylenHandle scene) const {
    const std::weak_ptr<PluginScene>* found = made.find(scene);
    std::shared_ptr<PluginScene> alive = found == nullptr ? nullptr : found->lock();
    if (!alive || alive->getOwner() == 0) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The scene {} left the stack and unloaded.", scene));
    }

    return alive;
}

std::shared_ptr<PluginScene> ScenesService::makePluginScene(std::string_view type) {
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

std::shared_ptr<core::Scene> ScenesService::takeScene(SceneClient scene) noexcept {
    if (!scene.isPresent()) {
        return nullptr;
    }

    const SceneObject* lent = SceneObject::find(scene);
    std::shared_ptr<core::Scene> taken = lent == nullptr ? nullptr : lent->getScene();
    scene.release();
    return taken;
}

ScenesService::Lent ScenesService::take(const ScenesClient::Change& options) const {
    Lent lent;
    if (options.custom.isPresent()) {
        lent.custom = true;
        if (const TransitionObject* transition = TransitionObject::find(options.custom)) {
            lent.effect = transition->getEffect();
            lent.curve = transition->getCurve();
            options.custom.release();
        } else {
            lent.built = std::make_shared<ContractTransition>(*engine, options.custom);
        }
    }

    const auto* loading = core::ContractChain::find<HaylenScenesScenesLoading>(options.next, HAYLEN_SCENES_SCENES_LOADING_TYPE);
    const LoadingViewClient view = loading == nullptr ? LoadingViewClient() : LoadingViewClient(loading->view);
    if (view.isPresent()) {
        if (const LoadingViewObject* lentView = LoadingViewObject::find(view)) {
            lent.view = lentView->getView();
            view.release();
        } else {
            lent.view = std::make_shared<ContractLoadingView>(view);
        }
    }

    return lent;
}

std::shared_ptr<core::Scene> ScenesService::requireScene(SceneClient scene) {
    if (!scene.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The call needs the scene.");
    }

    const SceneObject* lent = SceneObject::find(scene);
    if (lent == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kForeignScene));
    }

    return lent->getScene();
}

// A transition with a duration draws its custom effect or the effect of its name, and a change without either switches the scenes at once.
core::SceneManager::Transition ScenesService::toTransition(const ScenesClient::Change& options, Lent& lent) const {
    if (!std::isfinite(options.seconds) || options.seconds < 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The seconds of a transition must be a finite number of 0 or more.");
    }

    core::SceneManager::Transition transition{.blockInput = !options.inputDuringChange, .motionReduction = options.motionReduction};
    if (lent.custom) {
        if (!options.transition.empty() || !options.easing.empty()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "A change with a custom transition names no effect and no easing curve, since the custom transition holds both.");
        }

        transition.duration = options.seconds;
        if (lent.built) {
            lent.built->readNeeds();
            transition.ease = math::EasingCurve::custom([built = lent.built](float progress) { return built->ease(progress); });
            transition.effect = std::move(lent.built);
        } else {
            transition.ease = std::move(lent.curve);
            transition.effect = std::move(lent.effect);
        }

        return transition;
    }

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

// The callback is held first, so a change that the service refuses, for a scene of another implementation or a value that does not fit, releases it too.
core::SceneManager::Options ScenesService::toOptions(const ScenesClient::Change& options, Lent lent) const {
    core::SceneManager::Completion completion = toCompletion(options);
    if (lent.missing) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A change that brings a scene needs the scene.");
    }

    if (lent.foreign) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kForeignScene));
    }

    core::SceneManager::Options change{.transition = toTransition(options, lent), .parameters = options.parameters};
    const auto* loading = core::ContractChain::find<HaylenScenesScenesLoading>(options.next, HAYLEN_SCENES_SCENES_LOADING_TYPE);
    if (loading != nullptr) {
        for (const float seconds : {loading->delay, loading->minimumTime, loading->fadeOut}) {
            if (!std::isfinite(seconds)) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The loading delay, the minimum loading time and the loading fade-out must be finite numbers.");
            }

            if (seconds < 0.0F) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The loading delay, the minimum loading time and the loading fade-out cannot be negative.");
            }
        }

        change.loading = std::move(lent.view);
        change.loadingDelay = loading->delay;
        change.minimumLoadingTime = loading->minimumTime;
        change.loadingFadeOut = loading->fadeOut;
        change.unloadBeforeLoad = loading->unloadBeforeLoad;
    }

    change.completion = std::move(completion);
    change.owner = lifetimes->toLifetime(options.owner);
    return change;
}

} // namespace haylen::scenes
