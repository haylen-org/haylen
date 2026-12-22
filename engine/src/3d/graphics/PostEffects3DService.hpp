#pragma once

#include <memory>
#include <span>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/PostEffects3DProvider.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Renderer3D;

// The provider of `haylen.graphics3d.PostEffects3D`, which makes a `PostMaterial3D` of the shader of each effect of a plugin and adds it to the 3D renderer under its name until it is removed or its owner ends.
class PostEffects3DService final : public PostEffects3DProvider {
  public:
    explicit PostEffects3DService(Renderer3D& target) noexcept : renderer(target) {}

    // Takes the engine, whose GPU device runs the effects and whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every entry once the plugin stops, before its renderer stops.
    void stop() {
        effects.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, const PostEffects3DClient::Options& options, HaylenOwner owner) override;
    void remove(HaylenHandle effect) override;
    void set(HaylenHandle effect, std::string_view name, std::span<const float> values) override;

  private:
    // An effect that the renderer runs while its connection lasts.
    struct Effect {
        std::shared_ptr<PostMaterial3D> material;
        core::Connection connection;
    };

    [[nodiscard]] static PostMaterial3D::Options toOptions(std::string_view name, const PostEffects3DClient::Options& options);

    Renderer3D& renderer;
    core::Engine* engine = nullptr;
    core::OwnedEntries<Effect> effects{[](Effect effect) { effect.connection.disconnect(); }};
};

} // namespace haylen::graphics3d
