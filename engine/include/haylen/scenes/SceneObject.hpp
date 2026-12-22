#pragma once

#include <memory>

#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/SceneProvider.hpp"

namespace haylen::core {
class Scene;
}

namespace haylen::scenes {

// A scene of the engine lent as an object of the contract, which the functions of `haylen.scenes.Scenes` that take a scene release, so a service of a plugin receives the scenes of scripts, while the service of the engine takes the scene behind it back as it is.
class SceneObject final : public SceneProvider {
  public:
    // Lends the scene and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static SceneClient lend(std::shared_ptr<core::Scene> scene);

    // Returns the lent scene of the engine behind an object of the contract, or null for a scene of another implementation.
    [[nodiscard]] static SceneObject* find(const SceneClient& scene) noexcept;

    [[nodiscard]] const std::shared_ptr<core::Scene>& getScene() const noexcept {
        return scene;
    }

    void release() noexcept override;

  private:
    explicit SceneObject(std::shared_ptr<core::Scene> lent) noexcept;

    std::shared_ptr<core::Scene> scene;
};

} // namespace haylen::scenes
