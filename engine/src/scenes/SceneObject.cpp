#include "haylen/scenes/SceneObject.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/Scene.hpp"

namespace haylen::scenes {

SceneObject::SceneObject(std::shared_ptr<core::Scene> lent) noexcept : scene(std::move(lent)) {}

std::unique_ptr<SceneObject> SceneObject::make(std::shared_ptr<core::Scene> scene) {
    if (!scene) {
        throw std::invalid_argument("A scene to lend needs a scene.");
    }

    return std::unique_ptr<SceneObject>(new SceneObject(std::move(scene)));
}

// The receiver owns the lent object from here on and ends it with `release`.
SceneClient SceneObject::lend(std::shared_ptr<core::Scene> scene) {
    return make(std::move(scene)).release()->getClient();
}

// The spares take room for every object that was made, so an object that returns to them never allocates.
SceneClient SceneObject::lend(std::shared_ptr<core::Scene> scene, const std::shared_ptr<Spares>& spares) {
    if (!scene) {
        throw std::invalid_argument("A scene to lend needs a scene.");
    }

    if (spares->empty()) {
        spares->reserve(spares->capacity() + 1);
        spares->push_back(std::unique_ptr<SceneObject>(new SceneObject(nullptr)));
    }

    SceneObject* lent = spares->back().release();
    spares->pop_back();
    lent->scene = std::move(scene);
    lent->home = spares;
    return lent->getClient();
}

SceneObject* SceneObject::find(const SceneClient& scene) noexcept {
    return dynamic_cast<SceneObject*>(SceneProvider::findProvider(scene.getObject()));
}

void SceneObject::release() noexcept {
    scene.reset();
    const std::shared_ptr<Spares> spares = std::move(home);
    if (!spares) {
        delete this;
        return;
    }

    spares->push_back(std::unique_ptr<SceneObject>(this));
}

} // namespace haylen::scenes
