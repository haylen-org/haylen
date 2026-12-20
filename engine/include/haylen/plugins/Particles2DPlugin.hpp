#pragma once

#include <memory>

#include "haylen/2d/particles/Emitter.hpp"
#include "haylen/2d/particles/ImageShape.hpp"
#include "haylen/2d/particles/System.hpp"
#include "haylen/2d/particles/Trail.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/plugins/LiveObjects.hpp"

namespace haylen::plugins {

// Registers the `particles2d` asset type for the particle effects of `.particles` files, whose textures load as textures of the cache before the effect is finalized, and the `imageShape2d` asset type that image shapes of emitters load as. It follows the emitters, systems and trails that the app creates, so an app that redraws on change draws while one of them lives.
class Particles2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.particles2d.Particles2D";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    void track(const std::shared_ptr<particles2d::Emitter>& emitter);
    void track(const std::shared_ptr<particles2d::System>& system);
    void track(const std::shared_ptr<particles2d::Trail>& trail);

  private:
    // Whether an emitter, a system or a trail lives, which its next update moves.
    [[nodiscard]] bool isMoving() const;

    [[nodiscard]] static core::Json normalizeEffectOptions(const core::Json& options);
    [[nodiscard]] static core::Json textureOptions(const core::Json& fileOptions, const core::Json& loadOptions);
    [[nodiscard]] static particles2d::ImageShape::Options shapeOptionsFromJson(const core::Json& options);

    LiveObjects<particles2d::Emitter> emitters;
    LiveObjects<particles2d::System> systems;
    LiveObjects<particles2d::Trail> trails;
};

} // namespace haylen::plugins
