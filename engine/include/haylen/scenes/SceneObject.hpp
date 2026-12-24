#pragma once

#include <memory>
#include <vector>

#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/SceneProvider.hpp"

namespace haylen::core {
class Scene;
}

namespace haylen::scenes {

// A scene of the engine lent as an object of the contract, which the functions of `haylen.scenes.Scenes` that take a scene release, so a service of a plugin receives the scenes of scripts, while the service of the engine takes the scene behind it back as it is.
class SceneObject final : public SceneProvider {
  public:
    // The released objects that a lender keeps for the scenes it lends next, so lending a scene every frame allocates nothing.
    using Spares = std::vector<std::unique_ptr<SceneObject>>;

    // Makes the object of a scene for the calls that only ask about it, such as `isPreloaded`, which the caller keeps through its client and ends itself.
    [[nodiscard]] static std::unique_ptr<SceneObject> make(std::shared_ptr<core::Scene> scene);

    // Lends the scene and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static SceneClient lend(std::shared_ptr<core::Scene> scene);

    // Lends the scene through a spare object, which returns to the spares once the receiver released it.
    [[nodiscard]] static SceneClient lend(std::shared_ptr<core::Scene> scene, const std::shared_ptr<Spares>& spares);

    // Returns the lent scene of the engine behind an object of the contract, or null for a scene of another implementation.
    [[nodiscard]] static SceneObject* find(const SceneClient& scene) noexcept;

    [[nodiscard]] const std::shared_ptr<core::Scene>& getScene() const noexcept {
        return scene;
    }

    void release() noexcept override;

  private:
    explicit SceneObject(std::shared_ptr<core::Scene> lent) noexcept;

    std::shared_ptr<core::Scene> scene;
    std::shared_ptr<Spares> home;
};

} // namespace haylen::scenes
