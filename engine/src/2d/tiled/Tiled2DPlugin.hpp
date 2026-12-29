#pragma once

#include <map>
#include <string>
#include <vector>

#include "2d/tiled/Maps2DService.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics {
class Device;
class Image;
class ImageDecoders;
} // namespace haylen::graphics

namespace haylen::tiled {

// Registers the `tiled` asset type for `.tmj` maps, the `tiledWorld` type for `.world` files and the `tiledRules` type for automapping rules, and provides the maps of `haylen.tiled.Maps2D` to plugins of every language.
class Tiled2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.tiled.Tiled";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

  private:
    struct DecodedMap;
    struct DecodedRules;

    // Clears every pixel that matches the transparent color, the way Tiled shows images without an alpha channel.
    static void applyColorKey(graphics::Image& image, math::Color key);

    // Reads the text of the file of a request, whose bytes the request holds, or of a file beside it.
    [[nodiscard]] static std::string readText(const assets::Manager::Request& request, const std::string& path);

    // Reads a map, a tileset or a template of a request or beside its file, and names the files that it needs itself.
    [[nodiscard]] static core::Json readDocument(const assets::Manager::Request& request, const std::string& path);

    // Decodes the keyed images of the tilesets and image layers of a map on a worker thread, names the others as dependencies, and hands the map its textures on the frame thread.
    [[nodiscard]] static std::vector<Map2D::Image> getDrawnImages(const Map2D& map);
    static void decodeKeyedImages(const Map2D& map, const assets::Manager::Request& request, const graphics::ImageDecoders& decoders, const core::Json& textureJson, std::map<std::string, graphics::TextureImage>& images);
    static void addImageDependencies(const Map2D& map, const core::Json& textureJson, std::vector<assets::Manager::Dependency>& needed);
    static void attachImages(Map2D& map, const std::map<std::string, graphics::TextureImage>& keyed, assets::Manager& manager, graphics::Device& device, const core::Json& textureJson);

    // The options of a map: those of its textures and the `project` whose property types it reads.
    [[nodiscard]] static std::vector<std::string> getMapOptions();

    // Returns the options of a map without its `project`, the options its images load with.
    [[nodiscard]] static core::Json getTextureOptions(const core::Json& options);

    // Completes the options that the images of a map load with, and leaves `mipmaps` out while the app names none, since each image then decides it.
    [[nodiscard]] static core::Json normalizeTextureOptions(const assets::Manager& manager, const core::Json& options);

    // Returns the options that an image of a map loads with. An image whose tiles touch each other keeps no mipmaps unless the app asks for them, so a map drawn smaller than its tiles never shows the color of a neighbor along its joints.
    [[nodiscard]] static core::Json getImageOptions(const Map2D::Image& image, const core::Json& textureJson);

    Maps2DService maps;
    HaylenObject imageDecodersObject{};
};

} // namespace haylen::tiled
