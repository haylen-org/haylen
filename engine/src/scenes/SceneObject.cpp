#include "haylen/scenes/SceneObject.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/Scene.hpp"

namespace haylen::scenes {

SceneObject::SceneObject(std::shared_ptr<core::Scene> lent) noexcept : scene(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
SceneClient SceneObject::lend(std::shared_ptr<core::Scene> scene) {
    if (!scene) {
        throw std::invalid_argument("A scene to lend needs a scene.");
    }

    auto* lent = new SceneObject(std::move(scene));
    return lent->getClient();
}

SceneObject* SceneObject::find(const SceneClient& scene) noexcept {
    return dynamic_cast<SceneObject*>(SceneProvider::findProvider(scene.getObject()));
}

void SceneObject::release() noexcept {
    delete this;
}

} // namespace haylen::scenes
