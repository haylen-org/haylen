#include "plugins/GraphicsPlugin.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include "graphics/ShaderResource.hpp"
#include "graphics/VectorImageResource.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/graphics/ColorLut.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::plugins {

void GraphicsPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.graphics");
    definition.setName("Graphics");
}

void GraphicsPlugin::start(core::Engine& engine) {
    assets::Manager& assets = engine.getAssets();
    graphics::Device& device = engine.getGraphics();
    addTextures(assets, device);
    addImages(assets);
    addColorLuts(assets, device);
    addShaders(assets, device);
    addVectorImages(assets);
}

void GraphicsPlugin::addTextures(assets::Manager& assets, graphics::Device& device) {
    // clang-format off
    assets.addType<graphics::Texture>({
        .name = "texture",
        .extensions = {".png", ".jpg", ".jpeg", ".webp", ".tga", ".bmp", ".gif"},
        .normalize = [](const core::Json& options) { return graphics::TextureAssetOptions::write(graphics::TextureAssetOptions::read(options)); },
        .decode = [](assets::Manager::Request& request) -> std::shared_ptr<void> {
            return std::make_shared<graphics::TextureImage>(graphics::TextureImage::decode(request.bytes, graphics::TextureAssetOptions::read(request.options), request.path));
        },
        .finalize = [&device](std::shared_ptr<void> decoded, const assets::Manager::Request& request) -> std::shared_ptr<void> {
            const graphics::TextureImage& image = *std::static_pointer_cast<graphics::TextureImage>(decoded);
            const graphics::Texture texture = device.createTexture(image, graphics::TextureAssetOptions::read(request.options));
            device.setTextureLabel(texture, request.path);
            return texture.getResource();
        },
        .reload = [&device](const std::shared_ptr<void>& asset, assets::Manager::Request& request) {
            device.replaceTexture(graphics::Texture(std::static_pointer_cast<graphics::TextureResource>(asset)), graphics::TextureImage::decode(request.bytes, graphics::TextureAssetOptions::read(request.options), request.path));
        },
    }, [](const std::shared_ptr<void>& asset) { return graphics::Texture(std::static_pointer_cast<graphics::TextureResource>(asset)); }, getLifetime());
    // clang-format on
}

// An image file read into pixels on the CPU, decoded on the worker pool, which the app composes and packs before it becomes a texture.
void GraphicsPlugin::addImages(assets::Manager& assets) {
    // clang-format off
    assets.addType<std::shared_ptr<const graphics::Image>>({
        .name = "image",
        .extensions = {},
        .normalize = [](const core::Json& options) {
            core::JsonValidator::requireKnownOptions(options, {}, "image options");
            return core::Json::object();
        },
        .decode = [](assets::Manager::Request& request) -> std::shared_ptr<void> {
            return std::make_shared<graphics::Image>(graphics::Image::decode(request.bytes, graphics::Image::kMaxSide, request.path));
        },
        .finalize = [](std::shared_ptr<void> decoded, const assets::Manager::Request&) { return decoded; },
    }, [](const std::shared_ptr<void>& asset) { return std::static_pointer_cast<const graphics::Image>(asset); }, getLifetime());
    // clang-format on
}

// A table of colors that grades the colors of a screen, from a `.cube` or `.3dl` file or a strip of tiles in an image, which becomes a volume texture of half floats that blends between its steps.
void GraphicsPlugin::addColorLuts(assets::Manager& assets, graphics::Device& device) {
    // clang-format off
    assets.addType<graphics::Texture>({
        .name = "colorLut",
        .extensions = {".cube", ".3dl"},
        .normalize = [](const core::Json& options) {
            core::JsonValidator::requireKnownOptions(options, {}, "color table options");
            return core::Json::object();
        },
        .decode = [](assets::Manager::Request& request) -> std::shared_ptr<void> {
            return std::make_shared<graphics::ColorLut>(decodeColorLut(request));
        },
        .finalize = [&device](std::shared_ptr<void> decoded, const assets::Manager::Request& request) -> std::shared_ptr<void> {
            const graphics::Texture texture = makeColorLutTexture(device, *std::static_pointer_cast<graphics::ColorLut>(decoded));
            device.setTextureLabel(texture, request.path);
            return texture.getResource();
        },
    }, [](const std::shared_ptr<void>& asset) { return graphics::Texture(std::static_pointer_cast<graphics::TextureResource>(asset)); }, getLifetime());
    // clang-format on
}

// A `.shader` file that `haylen app shaders` compiled, which reloads in place when the file changes.
void GraphicsPlugin::addShaders(assets::Manager& assets, graphics::Device& device) {
    // clang-format off
    assets.addType<graphics::Shader>({
        .name = "shader",
        .extensions = {".shader"},
        .normalize = [](const core::Json& options) {
            core::JsonValidator::requireKnownOptions(options, {}, "shader asset options");
            return core::Json::object();
        },
        .decode = [](assets::Manager::Request& request) -> std::shared_ptr<void> {
            return graphics::Shader::parse(std::move(request.bytes), request.path).getResource();
        },
        .finalize = [&device](std::shared_ptr<void> decoded, const assets::Manager::Request&) -> std::shared_ptr<void> {
            const graphics::Shader shader(std::static_pointer_cast<graphics::ShaderResource>(decoded));
            shader.prepare(device);
            return decoded;
        },
        .reload = [&device](const std::shared_ptr<void>& asset, assets::Manager::Request& request) {
            graphics::Shader live(std::static_pointer_cast<graphics::ShaderResource>(asset));
            live.replace(graphics::Shader::parse(std::move(request.bytes), request.path));
            live.prepare(device);
        },
    }, [](const std::shared_ptr<void>& asset) { return graphics::Shader(std::static_pointer_cast<graphics::ShaderResource>(asset)); }, getLifetime());
    // clang-format on
}

void GraphicsPlugin::addVectorImages(assets::Manager& assets) {
    // clang-format off
    assets.addType<graphics::VectorImage>({
        .name = "vectorImage",
        .extensions = {".svg"},
        .normalize = [](const core::Json& options) {
            core::JsonValidator::requireKnownOptions(options, {}, "vector image asset options");
            return core::Json::object();
        },
        .decode = [](assets::Manager::Request& request) -> std::shared_ptr<void> {
            return graphics::VectorImage::parse(request.bytes).getResource();
        },
        .finalize = [](std::shared_ptr<void> decoded, const assets::Manager::Request&) { return decoded; },
    }, [](const std::shared_ptr<void>& asset) { return graphics::VectorImage(std::static_pointer_cast<graphics::VectorImageResource>(asset)); }, getLifetime());
    // clang-format on
}

graphics::ColorLut GraphicsPlugin::decodeColorLut(const assets::Manager::Request& request) {
    const std::string extension = io::Path::lowercaseExtension(request.path);
    if (extension == ".cube") {
        return graphics::ColorLut::parseCube(request.bytes, request.path);
    }

    if (extension == ".3dl") {
        return graphics::ColorLut::parse3dl(request.bytes, request.path);
    }

    return graphics::ColorLut::fromStrip(graphics::Image::decode(request.bytes, graphics::Image::kMaxSide, request.path), request.path);
}

graphics::Texture GraphicsPlugin::makeColorLutTexture(graphics::Device& device, const graphics::ColorLut& lut) {
    const std::vector<std::byte> texels = lut.toHalfTexels();
    const std::array<std::span<const std::byte>, 1> levels{std::span<const std::byte>(texels)};
    const int side = lut.getSize();
    const graphics::Device::TextureData data{.type = gpu::Device::TextureType::Volume, .width = side, .height = side, .depth = side, .format = gpu::Device::PixelFormat::Rgba16Float, .levels = levels};
    return device.createTexture(data, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
}

} // namespace haylen::plugins
