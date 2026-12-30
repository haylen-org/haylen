#include "graphics/GraphicsPlugin.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "graphics/ShaderResource.hpp"
#include "graphics/VectorImageResource.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/graphics/ColorLut.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FrameSourcesClient.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecodersClient.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/graphics/VectorFormatsClient.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemInfo.hpp"

namespace haylen::graphics {

void GraphicsPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.graphics");
    definition.setName("Graphics");
    definition.readSection(kSection);
    definition.provide(imageDecoders);
    definition.provide(ImageDecodersClient::kName, imageDecodersService.getObject());
    definition.provide(vectorFormats);
    definition.provide(VectorFormatsClient::kName, vectorFormatsService.getObject());
    definition.provide(externalTextures);
    definition.provide(gpu::DeviceClient::kName, deviceService.getObject());
    definition.provide(gpu::NativeInteropClient::kName, nativeInterop.getObject());
    definition.provide(FrameSourcesClient::kName, frameSources.getObject());
    definition.provide(OutputTapsClient::kName, outputTaps.getObject());
    definition.provide(TexturesClient::kName, textures.getObject());
    definition.provide(RenderTargetsClient::kName, renderTargets.getObject());
    definition.provide(ReadbacksClient::kName, readbacks.getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.hook<&GraphicsPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&GraphicsPlugin::uploadExternalTextures>(core::Stages::kPreUpdate);
}

void GraphicsPlugin::start(core::Engine& engine) {
    assets::Manager& assets = engine.getAssets();
    Device& device = engine.getGraphics();
    device.setPipelineMemory(engine.getSystem().getInfo().memoryBytes);
    const core::AppConfig& config = engine.getConfig();
    if (const auto section = config.sections.find(kSection); section != config.sections.end()) {
        const core::JsonReader reader = core::JsonReader::fromSection(section->second, io::Path::kAppConfigFile, kSection);
        reader.requireObject(kSectionKeys);
        Texture::Filter filter = device.getDefaultFilter();
        reader.readInto("textureFilter", filter);
        device.setDefaultFilter(filter);
    }

    imageDecodersService.start(core::Owners(engine.getKernel()));
    vectorFormatsService.start(core::Owners(engine.getKernel()));
    deviceService.start(device, engine.getFrameComposer(), getLifetime());
    nativeInterop.start(device);
    frameSources.start(core::LifetimesClient(lifetimesObject), engine.getFrameComposer());
    outputTaps.start(engine);
    engine.getTypes().add<Texture>();
    engine.getTypes().add<RenderTarget>();
    textures.start(engine, imageDecoders);
    renderTargets.start(engine, textures);
    readbacks.start(engine, textures, renderTargets);
    device.follow({.refill = [this, &device] { externalTextures.refill(device); }}, getLifetime());
    addTextures(assets, device);
    // clang-format off
    assets.addKind<Texture, TextureResource>("texture", engine.getTypes(), [&device](const Texture& texture, const assets::Manager::Request& request) {
        if (texture.isValid()) {
            device.setTexturePath(texture, request.path);
        }

        return texture.getResource();
    });
    // clang-format on
    addImages(assets);
    addColorLuts(assets, device);
    addShaders(assets, device);
    addVectorImages(assets);
    addVideos(assets);

    // The system may end an app in the background without a word, so the pipelines that wait for a write go to the disk as it leaves the screen.
    // clang-format off
    engine.getEvents().on<core::Engine::AppBackground>([&device](const core::Engine::AppBackground&, core::EventBus::Event&) {
        device.keepPipelines();
    }, {.priority = core::EventBus::kAfterApp, .owner = getLifetime()});

    engine.getEvents().on<core::Engine::AppLowMemory>([&device, &composer = engine.getFrameComposer()](const core::Engine::AppLowMemory& warning, core::EventBus::Event&) {
        device.releaseLevels(warning.level == platform::Event::MemoryLevel::Critical);
        device.releaseIdlePipelines();
        composer.releaseSpareImages();
    }, {.priority = core::EventBus::kAfterApp, .owner = getLifetime()});
    // clang-format on
}

void GraphicsPlugin::stop(core::Engine& engine) {
    engine.getGraphics().finishPipelines();
    externalTextures.clear();
    readbacks.stop();
    renderTargets.stop();
    textures.stop();
    outputTaps.stop();
    frameSources.stop();
    nativeInterop.stop();
    deviceService.stop();
    imageDecodersService.stop();
}

void GraphicsPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (externalTextures.hasNewFrame() || engine.getGraphics().isStreaming()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

void GraphicsPlugin::uploadExternalTextures(core::Engine& engine, const core::Plugin::StageContext&) {
    frameSources.releaseRetired();
    externalTextures.update(engine.getGraphics());
}

void GraphicsPlugin::addTextures(assets::Manager& assets, Device& device) {
    // clang-format off
    assets.addType<Texture, TextureImage, TextureResource>({
        .name = "texture",
        .extensions = {".png", ".jpg", ".jpeg", ".webp", ".tga", ".bmp", ".gif", ".hdr", ".ktx2"},
        .options = listTextureOptions(),
        .normalize = [&device](const core::Json& options) {
            core::Json written = TextureAssetOptions::write(device.settleFilter(TextureAssetOptions::read(TextureAssetOptions::pick(options))));
            if (!streamsLevels(options)) {
                return written;
            }

            // A texture that streams keeps the levels of its file unless the app turns them off, so the mipmaps that nobody named stay open until the file tells its levels.
            written["stream"] = true;
            if (!options.contains("mipmaps")) {
                written.erase("mipmaps");
            }

            return written;
        },
        .decode = [this, capabilities = device.getGpu().getCapabilities()](assets::Manager::Request& request) {
            return decodeTexture(request, capabilities);
        },
        .finalize = [&device](TextureImage image, const assets::Manager::Request& request) {
            Texture::Options options = TextureAssetOptions::read(TextureAssetOptions::pick(request.options));
            options.keepContent = request.inMemory;
            const Texture texture = device.createTexture(image, options);
            device.setTexturePath(texture, request.path);
            return texture.getResource();
        },
        .view = [](std::shared_ptr<TextureResource> resource) { return Texture(std::move(resource)); },
        .streams = [](const core::Json& options) { return streamsLevels(options); },
        .reload = [this, &device](const std::shared_ptr<TextureResource>& resource, assets::Manager::Request& request) {
            device.replaceTexture(Texture(resource), decodeTexture(request, device.getGpu().getCapabilities()));
        },
        .restore = [&device](const std::shared_ptr<TextureResource>& resource, const std::shared_ptr<TextureResource>& made) { device.restoreTexture(Texture(resource), Texture(made)); },
    }, getLifetime());
    // clang-format on
}

std::vector<std::string> GraphicsPlugin::listTextureOptions() {
    std::vector<std::string> names(TextureAssetOptions::kKeys.begin(), TextureAssetOptions::kKeys.end());
    names.emplace_back("stream");
    return names;
}

bool GraphicsPlugin::streamsLevels(const core::Json& options) {
    bool stream = false;
    core::JsonReader::fromSubject(options, "options of the asset type \"texture\"").readInto("stream", stream);
    return stream;
}

// A file without levels to stream, such as a PNG image or a small texture, loads whole.
TextureImage GraphicsPlugin::decodeTexture(assets::Manager::Request& request, const gpu::Device::Capabilities& capabilities) const {
    const Texture::Options options = TextureAssetOptions::read(TextureAssetOptions::pick(request.options));
    if (request.reader == nullptr) {
        return TextureImage::decode(request.bytes, options, capabilities, imageDecoders, request.path);
    }

    if (std::optional<TextureImage> streamed = TextureImage::stream(request.reader, 0, request.reader->getSize(), options, capabilities, request.path)) {
        return std::move(*streamed);
    }

    return TextureImage::decode(request.reader->readWhole(), options, capabilities, imageDecoders, request.path);
}

// An image file read into pixels on the CPU, decoded on the worker pool, which the app composes and packs before it becomes a texture.
void GraphicsPlugin::addImages(assets::Manager& assets) {
    // clang-format off
    assets.addType<std::shared_ptr<Image>, Image, Image>({
        .name = "image",
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [this](assets::Manager::Request& request) { return imageDecoders.decode(request.bytes, Image::kMaxSide, request.path); },
        .finalize = [](Image image, const assets::Manager::Request&) { return std::make_shared<Image>(std::move(image)); },
    }, getLifetime());
    // clang-format on
}

// A table of colors that grades the colors of a screen, from a `.cube` or `.3dl` file or a strip of tiles in an image, which becomes a volume texture of half floats that blends between its steps.
void GraphicsPlugin::addColorLuts(assets::Manager& assets, Device& device) {
    // clang-format off
    assets.addType<Texture, ColorLut, TextureResource>({
        .name = "colorLut",
        .extensions = {".cube", ".3dl"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [this](assets::Manager::Request& request) { return decodeColorLut(request, imageDecoders); },
        .finalize = [&device](ColorLut lut, const assets::Manager::Request& request) {
            const Texture texture = makeColorLutTexture(device, lut, request.inMemory);
            device.setTexturePath(texture, request.path);
            return texture.getResource();
        },
        .view = [](std::shared_ptr<TextureResource> resource) { return Texture(std::move(resource)); },
        .reload = [this, &device](const std::shared_ptr<TextureResource>& resource, assets::Manager::Request& request) {
            device.restoreTexture(Texture(resource), makeColorLutTexture(device, decodeColorLut(request, imageDecoders), resource->getOptions().keepContent));
        },
        .restore = [&device](const std::shared_ptr<TextureResource>& resource, const std::shared_ptr<TextureResource>& made) { device.restoreTexture(Texture(resource), Texture(made)); },
    }, getLifetime());
    // clang-format on
}

// A `.shader` file that the tooling compiled, which reloads in place when the file changes. A device may hold the code of its own shader language alone, so nothing reads the rest of the file.
void GraphicsPlugin::addShaders(assets::Manager& assets, Device& device) {
    const gpu::Language language = device.getGpu().getLanguage();
    // clang-format off
    assets.addType<Shader, std::shared_ptr<ShaderResource>, ShaderResource>({
        .name = "shader",
        .extensions = {".shader"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [language](assets::Manager::Request& request) { return Shader::load(*request.reader, request.path, language).getResource(); },
        .finalize = [&device](std::shared_ptr<ShaderResource> resource, const assets::Manager::Request&) {
            Shader(resource).prepare(device);
            return resource;
        },
        .view = [](std::shared_ptr<ShaderResource> resource) { return Shader(std::move(resource)); },
        .streams = [](const core::Json&) { return true; },
        .reload = [&device, language](const std::shared_ptr<ShaderResource>& resource, assets::Manager::Request& request) {
            Shader live(resource);
            live.replace(Shader::load(*request.reader, request.path, language));
            live.prepare(device);
        },
    }, getLifetime());
    // clang-format on
}

void GraphicsPlugin::addVectorImages(assets::Manager& assets) {
    // clang-format off
    assets.addType<VectorImage, std::shared_ptr<VectorImageResource>, VectorImageResource>({
        .name = "vectorImage",
        .extensions = {".svg"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [this](assets::Manager::Request& request) { return vectorFormats.open(request.bytes, request.path).getResource(); },
        .finalize = [](std::shared_ptr<VectorImageResource> resource, const assets::Manager::Request&) { return resource; },
        .view = [](std::shared_ptr<VectorImageResource> resource) { return VectorImage(std::move(resource)); },
    }, getLifetime());
    // clang-format on
}

ColorLut GraphicsPlugin::decodeColorLut(const assets::Manager::Request& request, const ImageDecoders& decoders) {
    if (std::optional<ColorLut> table = ColorLut::parse(request.bytes, request.path)) {
        return std::move(*table);
    }

    return ColorLut::fromStrip(decoders.decode(request.bytes, Image::kMaxSide, request.path), request.path);
}

Texture GraphicsPlugin::makeColorLutTexture(Device& device, const ColorLut& lut, bool keepContent) {
    const std::vector<std::byte> texels = lut.toHalfTexels();
    const std::array<std::span<const std::byte>, 1> levels{std::span<const std::byte>(texels)};
    const int side = lut.getSize();
    const Device::TextureData data{.type = gpu::Device::TextureType::Volume, .width = side, .height = side, .depth = side, .format = gpu::Device::PixelFormat::Rgba16Float, .levels = levels};
    return device.createTexture(data, {.filter = Texture::Filter::Linear, .mipmaps = false, .keepContent = keepContent});
}

// A video file plays as it streams from the package, so its asset only brings the file onto the device and keeps it there while a video holds it. A change of the file keeps the asset, and the video plugin opens the videos of the file again. A video from the bytes of the app keeps the reader of its bytes, which every video of it reads.
void GraphicsPlugin::addVideos(assets::Manager& assets) {
    // clang-format off
    assets.addType<std::shared_ptr<VideoFile>, std::string, VideoFile>({
        .name = "video",
        .extensions = {".mp4", ".m4v", ".mov", ".webm"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return request.path; },
        .finalize = [](std::string path, const assets::Manager::Request& request) {
            auto file = std::make_shared<VideoFile>(std::move(path), request.inMemory ? request.reader : nullptr);
            if (request.converted && !request.inMemory) {
                file->setConverted(request.reader);
            }

            return file;
        },
        .streams = [](const core::Json&) { return true; },
        .reload = [](const std::shared_ptr<VideoFile>& file, assets::Manager::Request& request) {
            if (request.converted) {
                file->setConverted(request.reader);
            }
        },
    }, getLifetime());
    // clang-format on
}

} // namespace haylen::graphics
