#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/DeviceService.hpp"
#include "graphics/FrameSourcesService.hpp"
#include "graphics/ImageDecodersService.hpp"
#include "graphics/NativeInteropService.hpp"
#include "graphics/OutputTapsService.hpp"
#include "graphics/ReadbacksService.hpp"
#include "graphics/RenderTargetsService.hpp"
#include "graphics/TexturesService.hpp"
#include "graphics/VectorFormatsService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/VectorFormats.hpp"

namespace haylen::graphics {
class ColorLut;
class Device;
} // namespace haylen::graphics

namespace haylen::graphics {

// The built-in plugin `haylen.graphics`, which owns the asset types of the graphics that both dimensions draw: `texture`, `image`, `colorLut`, `shader`, `vectorImage` and `video`, whose typed loads hand out a `graphics::Texture`, a `graphics::Image`, a `graphics::Texture`, a `graphics::Shader`, a `graphics::VectorImage` and a `graphics::VideoFile`. It provides the decoders of image files, which every image that the engine reads goes through, as the source-only service `haylen.graphics.ImageFormats` and to plugins of any language as `haylen.graphics.ImageDecoders`, the formats of vector images the same way as `haylen.graphics.VectorImages` and `haylen.graphics.VectorFormats`, the external textures of the engine, which it uploads at the start of every frame before the update, `haylen.gpu.Device`, which tells plugins of every language what the GPU device draws through, runs and can do and hands them the device itself, `haylen.gpu.NativeInterop`, which hands them the native objects of the device and the scopes where they record native commands, `haylen.graphics.FrameSources`, whose sources of plugins draw into the frames of the composer of the engine, `haylen.graphics.OutputTaps`, whose taps of plugins hear the image of every output of every frame, and `haylen.graphics.Textures`, `haylen.graphics.RenderTargets` and `haylen.graphics.Readbacks`, by which plugins make, change and read images on the GPU.
class GraphicsPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);
    void uploadExternalTextures(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    static constexpr std::string_view kSection = "graphics";
    static constexpr std::array<std::string_view, 1> kSectionKeys{"textureFilter"};

    // The table of a color table asset by the extension of its file: a `.cube` file, a `.3dl` file, or an image that holds a strip of tiles.
    [[nodiscard]] static ColorLut decodeColorLut(const assets::Manager::Request& request, const ImageDecoders& decoders);
    [[nodiscard]] static Texture makeColorLutTexture(Device& device, const ColorLut& lut, bool keepContent);

    // The options of a texture asset are those of `TextureAssetOptions` and `stream`, which makes the texture load its levels as draws ask for them.
    [[nodiscard]] static std::vector<std::string> listTextureOptions();
    [[nodiscard]] static bool streamsLevels(const core::Json& options);
    [[nodiscard]] TextureImage decodeTexture(assets::Manager::Request& request, const gpu::Device::Capabilities& capabilities) const;

    void addTextures(assets::Manager& assets, Device& device);
    void addImages(assets::Manager& assets);
    void addColorLuts(assets::Manager& assets, Device& device);
    void addShaders(assets::Manager& assets, Device& device);
    void addVectorImages(assets::Manager& assets);
    void addVideos(assets::Manager& assets);

    ImageDecoders imageDecoders;
    ImageDecodersService imageDecodersService{imageDecoders};
    VectorFormats vectorFormats;
    VectorFormatsService vectorFormatsService{vectorFormats};
    ExternalTextures externalTextures;
    DeviceService deviceService;
    NativeInteropService nativeInterop;
    FrameSourcesService frameSources;
    OutputTapsService outputTaps;
    TexturesService textures;
    RenderTargetsService renderTargets;
    ReadbacksService readbacks;
    HaylenObject lifetimesObject{};
};

} // namespace haylen::graphics
