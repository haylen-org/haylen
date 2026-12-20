#pragma once

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {
class ColorLut;
class Device;
} // namespace haylen::graphics

namespace haylen::plugins {

// The built-in plugin `haylen.graphics`, which owns the asset types of the graphics that both dimensions draw: `texture`, `image`, `colorLut`, `shader`, `vectorImage` and `video`, whose typed loads hand out a `graphics::Texture`, a `graphics::Image`, a `graphics::Texture`, a `graphics::Shader`, a `graphics::VectorImage` and a `graphics::VideoFile`. It provides the external textures of the engine, which it uploads at the start of every frame before the update.
class GraphicsPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);
    void uploadExternalTextures(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    // The table of a color table asset by the extension of its file: a `.cube` file, a `.3dl` file, or an image that holds a strip of tiles.
    [[nodiscard]] static graphics::ColorLut decodeColorLut(const assets::Manager::Request& request);
    [[nodiscard]] static graphics::Texture makeColorLutTexture(graphics::Device& device, const graphics::ColorLut& lut);

    void addTextures(assets::Manager& assets, graphics::Device& device);
    void addImages(assets::Manager& assets);
    void addColorLuts(assets::Manager& assets, graphics::Device& device);
    void addShaders(assets::Manager& assets, graphics::Device& device);
    void addVectorImages(assets::Manager& assets);
    void addVideos(assets::Manager& assets);

    graphics::ExternalTextures externalTextures;
};

} // namespace haylen::plugins
