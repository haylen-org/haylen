#include "2d/tiled/Tiled2DPlugin.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <memory>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/tiled/MapParser2D.hpp"
#include "haylen/2d/tiled/AutoMapper2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/PropertyTypes2D.hpp"
#include "haylen/2d/tiled/TiledWorld2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::tiled {

void Tiled2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.tiled");
    definition.setName("Tiled maps");
    definition.provide(*this);
    definition.provide(Maps2DClient::kName, maps.getObject());
    definition.require(graphics::ImageDecoders::kService, imageDecodersObject);
}

struct Tiled2DPlugin::DecodedMap {
    Map2D map;
    std::map<std::string, graphics::TextureImage> keyed;
};

struct Tiled2DPlugin::DecodedRules {
    std::shared_ptr<AutoMapper2D> mapper;
    std::map<std::string, graphics::TextureImage> keyed;
};

void Tiled2DPlugin::applyColorKey(graphics::Image& image, math::Color key) {
    const std::uint32_t target = key.withAlpha(1.0F).toRgba8();
    for (int y = 0; y < image.getHeight(); ++y) {
        for (int x = 0; x < image.getWidth(); ++x) {
            if (image.getPixel(x, y).withAlpha(1.0F).toRgba8() == target) {
                image.setPixel(x, y, math::Color::transparent());
            }
        }
    }
}

// The images of the tilesets of special automapping tiles never draw, so they stay unread, since the tileset Tiled adds for them names an image of the editor.
std::vector<Map2D::Image> Tiled2DPlugin::getDrawnImages(const Map2D& map) {
    std::set<std::string> skipped;
    for (const Map2D::TilesetReference& reference : map.tilesets) {
        const Tileset2D& tileset = *reference.tileset;
        // clang-format off
        const bool special = tileset.tileCount > 0 && std::ranges::all_of(std::views::iota(0, tileset.tileCount), [&tileset](int id) {
            const Tile2D* tile = tileset.findTile(static_cast<std::uint32_t>(id));
            return tile != nullptr && tile->properties.has("MatchType");
        });
        // clang-format on
        if (special) {
            skipped.insert(tileset.image);
            for (const auto& [id, tile] : tileset.tiles) {
                skipped.insert(tile.image);
            }
        }
    }

    std::vector<Map2D::Image> drawn = map.getImages();
    std::erase_if(drawn, [&skipped](const Map2D::Image& entry) { return skipped.contains(entry.path); });
    return drawn;
}

std::string Tiled2DPlugin::readText(const assets::Manager::Request& request, const std::string& path) {
    return path == request.path ? std::string(request.bytes.begin(), request.bytes.end()) : request.package->readAssetText(path);
}

core::Json Tiled2DPlugin::readDocument(const assets::Manager::Request& request, const std::string& path) {
    core::Json document = core::JsonValidator::parse(readText(request, path), path);
    request.expect(MapParser2D::listFiles(document, path));
    return document;
}

// Only the images with a color key decode with the map, since their pixels differ from the file, and the others load through the texture cache as dependencies.
void Tiled2DPlugin::decodeKeyedImages(const Map2D& map, const assets::Manager::Request& request, const graphics::ImageDecoders& decoders, const core::Json& textureJson, std::map<std::string, graphics::TextureImage>& images) {
    std::vector<Map2D::Image> keyed = getDrawnImages(map);
    std::erase_if(keyed, [](const Map2D::Image& entry) { return !entry.transparentColor; });
    std::vector<std::string> files;
    std::ranges::transform(keyed, std::back_inserter(files), &Map2D::Image::path);
    request.expect(files);
    for (const Map2D::Image& entry : keyed) {
        if (images.contains(entry.path)) {
            continue;
        }

        const graphics::Texture::Options options = graphics::TextureAssetOptions::read(getImageOptions(entry, textureJson));
        graphics::Image pixels = decoders.decode(request.package->readAsset(entry.path), graphics::Image::kMaxSide, entry.path);
        applyColorKey(pixels, *entry.transparentColor);
        if (options.blendsPixels()) {
            pixels.bleed();
        }

        images.emplace(entry.path, graphics::TextureImage::prepare(std::move(pixels), options));
    }
}

void Tiled2DPlugin::addImageDependencies(const Map2D& map, const core::Json& textureJson, std::vector<assets::Manager::Dependency>& needed) {
    for (const Map2D::Image& entry : getDrawnImages(map)) {
        const bool listed = std::ranges::any_of(needed, [&entry](const assets::Manager::Dependency& dependency) { return dependency.path == entry.path; });
        if (!entry.transparentColor && !listed) {
            needed.push_back({.type = "texture", .path = entry.path, .options = getImageOptions(entry, textureJson)});
        }
    }
}

// Images without a color key share the texture cache, which loaded them as dependencies, and keyed images stay private to the map. The skipped images of special tiles have no texture.
void Tiled2DPlugin::attachImages(Map2D& map, const std::map<std::string, graphics::TextureImage>& keyed, assets::Manager& manager, graphics::Device& device, const core::Json& textureJson) {
    const std::vector<Map2D::Image> drawn = getDrawnImages(map);
    // clang-format off
    map.attachTextures([&](const std::string& path) {
        const auto image = std::ranges::find(drawn, path, &Map2D::Image::path);
        if (image == drawn.end()) {
            return graphics::Texture();
        }

        const core::Json options = getImageOptions(*image, textureJson);
        const auto found = keyed.find(path);
        if (found != keyed.end()) {
            return device.createTexture(found->second, graphics::TextureAssetOptions::read(options));
        }

        return manager.load<graphics::Texture>("texture", path, options);
    });
    // clang-format on
}

std::vector<std::string> Tiled2DPlugin::getMapOptions() {
    std::vector<std::string> options(graphics::TextureAssetOptions::kKeys.begin(), graphics::TextureAssetOptions::kKeys.end());
    options.emplace_back("project");
    return options;
}

core::Json Tiled2DPlugin::getTextureOptions(const core::Json& options) {
    core::Json texture = options;
    texture.erase("project");
    return texture;
}

core::Json Tiled2DPlugin::normalizeTextureOptions(const assets::Manager& manager, const core::Json& options) {
    core::Json normalized = manager.normalizeOptions("texture", options);
    if (!options.contains("mipmaps")) {
        normalized.erase("mipmaps");
    }

    return normalized;
}

core::Json Tiled2DPlugin::getImageOptions(const Map2D::Image& image, const core::Json& textureJson) {
    core::Json options = textureJson;
    if (image.tilesTouch && !options.contains("mipmaps")) {
        options["mipmaps"] = false;
    }

    return options;
}

void Tiled2DPlugin::start(core::Engine& engine) {
    engine.getTypes().add<Map2D>();
    maps.start(engine);
    const graphics::ImageDecoders& decoders = engine.getService<graphics::ImageDecoders>();
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<Map2D>, std::shared_ptr<DecodedMap>, Map2D>({
        .name = "tiled",
        .extensions = {".tmj"},
        .options = getMapOptions(),
        .normalize = [&manager = engine.getAssets()](const core::Json& options) {
            core::Json normalized = normalizeTextureOptions(manager, getTextureOptions(options));
            if (options.contains("project")) {
                const core::Json& project = options.at("project");
                if (!project.is_string() || project.get<std::string>().empty()) {
                    throw std::invalid_argument("The \"project\" of a Tiled map is the path of its \".tiled-project\" file.");
                }

                normalized["project"] = manager.locate(project.get<std::string>());
            }

            return normalized;
        },
        .decode = [&decoders](assets::Manager::Request& request) {
            const auto reader = [&request](const std::string& path) { return readDocument(request, path); };
            auto decoded = std::make_shared<DecodedMap>();
            const core::Json document = core::Json::parse(request.bytes.begin(), request.bytes.end());
            request.expect(MapParser2D::listFiles(document, request.path));
            decoded->map = Map2D::parse(document, request.path, reader);
            if (request.options.contains("project")) {
                const auto project = request.options.at("project").get<std::string>();
                decoded->map.applyPropertyTypes(PropertyTypes2D::parse(reader(project), project));
            }

            decodeKeyedImages(decoded->map, request, decoders, getTextureOptions(request.options), decoded->keyed);
            return decoded;
        },
        .finalize = [&manager = engine.getAssets(), &device = engine.getGraphics()](std::shared_ptr<DecodedMap> decoded, const assets::Manager::Request& request) {
            attachImages(decoded->map, decoded->keyed, manager, device, getTextureOptions(request.options));
            return std::make_shared<Map2D>(std::move(decoded->map));
        },
        .dependencies = [](const std::shared_ptr<DecodedMap>& decoded, const assets::Manager::Request& request) {
            std::vector<assets::Manager::Dependency> needed;
            addImageDependencies(decoded->map, getTextureOptions(request.options), needed);
            return needed;
        },
    }, getLifetime());
    engine.getAssets().addType<std::shared_ptr<AutoMapper2D>, std::shared_ptr<DecodedRules>, AutoMapper2D>({
        .name = "tiledRules",
        .options = {graphics::TextureAssetOptions::kKeys.begin(), graphics::TextureAssetOptions::kKeys.end()},
        .normalize = [&manager = engine.getAssets()](const core::Json& options) { return normalizeTextureOptions(manager, options); },
        .decode = [&decoders](assets::Manager::Request& request) {
            const auto readRules = [&request](const std::string& path) { return readText(request, path); };
            const auto readJson = [&request](const std::string& path) { return readDocument(request, path); };
            auto decoded = std::make_shared<DecodedRules>();
            decoded->mapper = std::make_shared<AutoMapper2D>(AutoMapper2D::load(request.path, readRules, readJson));
            for (const AutoMapper2D::RuleMap& ruleMap : decoded->mapper->getRuleMaps()) {
                decodeKeyedImages(*ruleMap.map, request, decoders, request.options, decoded->keyed);
            }

            return decoded;
        },
        .finalize = [&manager = engine.getAssets(), &device = engine.getGraphics()](std::shared_ptr<DecodedRules> decoded, const assets::Manager::Request& request) {
            for (const AutoMapper2D::RuleMap& ruleMap : decoded->mapper->getRuleMaps()) {
                attachImages(*ruleMap.map, decoded->keyed, manager, device, request.options);
            }

            return decoded->mapper;
        },
        .dependencies = [](const std::shared_ptr<DecodedRules>& decoded, const assets::Manager::Request& request) {
            std::vector<assets::Manager::Dependency> needed;
            for (const AutoMapper2D::RuleMap& ruleMap : decoded->mapper->getRuleMaps()) {
                addImageDependencies(*ruleMap.map, request.options, needed);
            }

            return needed;
        },
    }, getLifetime());
    engine.getAssets().addType<std::shared_ptr<TiledWorld2D>, std::shared_ptr<TiledWorld2D>, TiledWorld2D>({
        .name = "tiledWorld",
        .extensions = {".world"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) {
            const std::vector<std::string> files = request.package->listAssets(io::Path::directory(request.path));
            return std::make_shared<TiledWorld2D>(TiledWorld2D::parse(core::Json::parse(request.bytes.begin(), request.bytes.end()), request.path, files));
        },
        .finalize = [](std::shared_ptr<TiledWorld2D> world, const assets::Manager::Request&) { return world; },
    }, getLifetime());
    // clang-format on
}

void Tiled2DPlugin::stop(core::Engine&) {
    maps.stop();
}

} // namespace haylen::tiled
