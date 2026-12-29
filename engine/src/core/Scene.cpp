#include "haylen/core/Scene.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/core/TypeBuilder.hpp"

namespace haylen::core {

void Scene::describe(TypeBuilder<Scene>& type) {
    type.name("Scene").property<&Scene::getName>("name").property<&Scene::getState>("state");
}

std::string Scene::getName() const {
    return "Scene";
}

void Scene::load(Engine&, SceneLoad&) {}

void Scene::enter(Engine&, const Variant&) {}

void Scene::enterTransitionFinished(Engine&) {}

void Scene::exitTransitionStarted(Engine&) {}

void Scene::exit(Engine&) {}

void Scene::unload(Engine&) {}

void Scene::covered(Engine&) {}

void Scene::uncovered(Engine&) {}

void Scene::paused(Engine&) {}

void Scene::unpaused(Engine&) {}

void Scene::fixedUpdate(Engine&, float) {}

void Scene::update(Engine&, float) {}

void Scene::lateUpdate(Engine&, float) {}

void Scene::render(Engine&) {}

void Scene::ui(Engine&) {}

bool Scene::isTransparent() const {
    return false;
}

ProcessMode Scene::getProcessMode() const {
    return ProcessMode::Inherit;
}

const std::shared_ptr<nodes::World>& Scene::getWorld() const {
    if (!world) {
        throw std::logic_error("The scene has no world: a scene owns its world from the start of its load until it unloads, in an app that keeps the plugin \"haylen.nodes\".");
    }

    return world;
}

SceneLoad::Progress Scene::getLoadProgress() const {
    if (loading) {
        return loading->getProgress();
    }

    return {.value = state == State::Created || state == State::Unloaded ? 0.0F : 1.0F};
}

} // namespace haylen::core
