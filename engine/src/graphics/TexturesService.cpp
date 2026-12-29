#include "graphics/TexturesService.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <varn/dataview/DataView.h>
#include <vector>

#include "gpu/PlatformFrames.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::graphics {

void TexturesService::start(core::Engine& owner, const ImageDecoders& imageDecoders) {
    engine = &owner;
    decoders = &imageDecoders;
}

void TexturesService::stop() {
    lifetime.end();
    decodes.clear();
    textures.clear();
}

Device& TexturesService::getDevice() const noexcept {
    return engine->getGraphics();
}

const Texture& TexturesService::get(HaylenHandle texture) const {
    const std::shared_ptr<Texture>* found = textures.find(texture);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The texture {} was released or its owner ended.", texture));
    }

    return **found;
}

HaylenHandle TexturesService::add(const Texture& texture, HaylenOwner owner) {
    return textures.add(std::make_shared<Texture>(texture), core::Owners(engine->getKernel()).toLifetime(owner));
}

Texture::Options TexturesService::toOptions(const TexturesClient::Settings& settings) {
    using Filter = TexturesClient::Filter;
    // clang-format off
    const auto readFilter = [](Filter filter, std::string_view name) -> std::optional<Texture::Filter> {
        if (filter == Filter::Automatic) {
            return std::nullopt;
        }

        return core::ContractEnums::convert<Texture::Filter>(filter, name);
    };
    // clang-format on

    Texture::Options made;
    made.filter = readFilter(settings.filter, "filter");
    made.minFilter = readFilter(settings.minFilter, "filter of a smaller draw");
    made.mipFilter = readFilter(settings.mipFilter, "filter between mip levels");
    made.wrapU = core::ContractEnums::convert<Texture::Wrap>(settings.wrapU, "wrap");
    made.wrapV = core::ContractEnums::convert<Texture::Wrap>(settings.wrapV, "wrap");
    made.wrapW = core::ContractEnums::convert<Texture::Wrap>(settings.wrapW, "wrap");
    made.borderColor = core::ContractEnums::convert<Texture::BorderColor>(settings.borderColor, "border color");

    const auto mipmaps = core::ContractEnums::convert<TexturesClient::Mipmaps>(settings.mipmaps, "setting of mipmaps");
    if (mipmaps != TexturesClient::Mipmaps::Automatic) {
        made.mipmaps = mipmaps == TexturesClient::Mipmaps::Keep;
    }

    if (settings.anisotropy != 0) {
        made.anisotropy = DeviceCalls::toInt(settings.anisotropy);
    }

    made.lodBias = settings.lodBias;
    made.minLod = settings.minLod;
    if (settings.maxLod != 0.0F) {
        made.maxLod = settings.maxLod;
    }

    if (settings.colorSpace != TexturesClient::ColorSpace::Automatic) {
        made.colorSpace = core::ContractEnums::convert<Texture::ColorSpace>(settings.colorSpace, "color space");
    }

    made.keepContent = !settings.discardContent;
    made.announcesLoss = !settings.quietLoss;
    return made;
}

HaylenHandle TexturesService::create(HaylenOwner owner, const TexturesClient::Options& options) {
    // clang-format off
    const Texture made = DeviceCalls::run([&] { return make(options); });
    // clang-format on
    if (!options.label.empty()) {
        getDevice().setTextureLabel(made, options.label);
    }

    return add(made, owner);
}

Texture TexturesService::make(const TexturesClient::Options& options) const {
    std::vector<std::span<const std::byte>> levels;
    levels.reserve(options.levels.size());
    for (const HaylenBytes& level : options.levels) {
        levels.push_back(core::ContractValues::fromC(level));
    }

    const auto type = core::ContractEnums::convert<gpu::TextureType>(options.type, "type of a texture");
    const bool cube = type == gpu::TextureType::Cube || type == gpu::TextureType::CubeArray;
    const Device::TextureData data{
        .type = type,
        .width = DeviceCalls::toInt(options.width),
        .height = DeviceCalls::toInt(options.height),
        .layers = options.layers == 0 ? (cube ? 6 : 1) : DeviceCalls::toInt(options.layers),
        .depth = std::max(DeviceCalls::toInt(options.depth), 1),
        .format = core::ContractEnums::convert<gpu::PixelFormat>(options.format, "pixel format"),
        .levels = levels,
    };

    Texture::Options settings = getDevice().settleFilter(toOptions(options.settings), data.format);
    if (settings.colorSpace == Texture::ColorSpace::DisplayP3) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A texture made of its pixels holds colors of sRGB or linear values. Decode the file of an image of Display P3, whose colors the engine converts.");
    }

    Device& device = getDevice();
    const auto usage = core::ContractEnums::convert<TexturesClient::Usage>(options.usage, "usage of a texture");
    if (usage == TexturesClient::Usage::Storage) {
        return device.createStorageTexture(data, settings);
    }

    if (usage == TexturesClient::Usage::Dynamic) {
        return levels.empty() ? device.createDynamicTexture(data, options.fill, settings) : device.createDynamicTexture(data, settings);
    }

    // The smaller levels of a texture that names no setting come from the GPU, where it makes them in the format.
    if (levels.size() <= 1 && !settings.mipmaps) {
        settings.mipmaps = settings.hasMipmaps() && device.getGpu().getCapabilities().getFormat(data.format).mipmaps;
    }

    return levels.empty() ? device.createTexture(data, options.fill, settings) : device.createTexture(data, settings);
}

void TexturesService::decode(varn_dataview* encoded, const TexturesClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) {
    const core::Owners owners(engine->getKernel());
    // clang-format off
    decodes.begin(decoded, owners, owner, [&](HaylenHandle waiting) {
        core::PendingCallbacks::require(decoded, "Textures.decode");
        beginDecode(waiting, encoded, options, owners.toLifetime(owner));
    });
    // clang-format on
}

// The worker holds only the bytes of the file and the options, so the callback and the texture that takes the image stay with the frame thread.
void TexturesService::beginDecode(HaylenHandle waiting, varn_dataview* encoded, const TexturesClient::DecodeOptions& options, const core::Lifetime& owner) {
    if (encoded == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A decode needs the bytes of an image file.");
    }

    const auto usage = core::ContractEnums::convert<TexturesClient::Usage>(options.usage, "usage of a texture");
    if (usage == TexturesClient::Usage::Storage) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A decode makes a fixed or a dynamic texture. Dispatches of compute programs write the pixels of a storage texture.");
    }

    Decode decode{.options = toOptions(options.settings), .handle = options.into, .owner = owner, .dynamic = usage == TexturesClient::Usage::Dynamic, .label = std::string(options.label)};
    if (options.into != 0) {
        decode.into = get(options.into);
        decode.options = decode.into.getOptions();
    }

    const auto sampling = core::ContractEnums::convert<TextureImage::Sampling>(options.sampling, "sampling of an image");
    // clang-format off
    static_cast<void>(engine->getJobs().run([view = varn::dataview::DataView::share(encoded), settings = decode.options, sampling, label = decode.label, capabilities = getDevice().getGpu().getCapabilities(), readers = decoders] {
        const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(view.data()), view.size());
        return TextureImage::decode(bytes, settings, capabilities, *readers, label, sampling);
    }, [this, waiting, alive = lifetime.getLifetime(), decode = std::move(decode)](const core::Result<TextureImage>& image) {
        if (!alive.isEnded()) {
            finish(waiting, decode, image);
        }
    }, {.owner = owner}));
    // clang-format on
}

void TexturesService::finish(HaylenHandle callback, const Decode& decode, const core::Result<TextureImage>& image) {
    if (!decodes.isWaiting(callback)) {
        return;
    }

    const core::Result<HaylenHandle> texture = image.isOk() ? core::Result<HaylenHandle>::attempt([&] { return take(decode, image.getValue()); }) : core::Result<HaylenHandle>(image.getFailure());
    const core::ContractFailure failure = core::ContractFailure::of(texture);
    TexturesClient::Decoded result{.outcome = TexturesClient::Outcome::Failed, .code = failure.code, .message = failure.message};
    if (texture.isOk()) {
        result.outcome = TexturesClient::Outcome::Completed;
        result.texture = texture.getValue();
    }

    decodes.answer(callback, result);
}

HaylenHandle TexturesService::take(const Decode& decode, const TextureImage& image) {
    Device& device = getDevice();
    if (decode.handle != 0) {
        static_cast<void>(get(decode.handle));
        device.replaceTexture(decode.into, image);
        return decode.handle;
    }

    if (decode.dynamic && image.getImage().getWidth() == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "Only an image of bytes, such as a PNG file, makes a dynamic texture, and this one holds other pixels. Decode it into a fixed texture.");
    }

    Texture::Options options = decode.options;
    if (decode.dynamic) {
        options.mipmaps = options.mipmaps.value_or(false);
    }

    const Texture made = decode.dynamic ? device.createDynamicTexture(image.getImage(), options) : device.createTexture(image, options);
    device.setTextureLabel(made, decode.label);
    return textures.add(std::make_shared<Texture>(made), decode.owner);
}

HaylenHandle TexturesService::createView(HaylenOwner owner, HaylenHandle texture, const TexturesClient::ViewOptions& options) {
    const Texture& viewed = get(texture);
    const auto type = core::ContractEnums::convert<gpu::TextureType>(options.type, "type of a texture");
    const int layers = type == gpu::TextureType::Cube ? 6 : 1;
    const Device::TextureView view{
        .type = type,
        .mipLevel = DeviceCalls::toInt(options.mipLevel),
        .mipLevels = options.mipLevels == 0 ? 1 : DeviceCalls::toInt(options.mipLevels),
        .layer = DeviceCalls::toInt(options.layer),
        .layers = options.layers == 0 ? layers : DeviceCalls::toInt(options.layers),
    };

    // clang-format off
    return add(DeviceCalls::run([&] { return getDevice().createView(viewed, view); }), owner);
    // clang-format on
}

void TexturesService::update(HaylenHandle texture, const TexturesClient::Update& update) {
    const Texture& changed = get(texture);
    const bool whole = update.width == 0 && update.height == 0;
    const gpu::Device::Region region{
        .x = DeviceCalls::toInt(update.x),
        .y = DeviceCalls::toInt(update.y),
        .width = whole ? changed.getWidth() : DeviceCalls::toInt(update.width),
        .height = whole ? changed.getHeight() : DeviceCalls::toInt(update.height),
    };

    const std::span<const std::uint8_t> pixels(reinterpret_cast<const std::uint8_t*>(update.pixels.data()), update.pixels.size());
    // clang-format off
    DeviceCalls::run([&] { getDevice().updateTextureRegion(changed, DeviceCalls::toInt(update.layer), pixels, region, update.rowBytes); });
    // clang-format on
}

void TexturesService::replace(HaylenHandle texture, const TexturesClient::Image& image) {
    const Texture& changed = get(texture);
    const std::uint64_t count = static_cast<std::uint64_t>(image.width) * image.height;
    if (count == 0 || image.pixels.size() % 4 != 0 || image.pixels.size() / 4 != count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("An image of {} by {} pixels takes four bytes for each of at least one pixel, and this one brings {} bytes.", image.width, image.height, image.pixels.size()));
    }

    const auto* const first = reinterpret_cast<const std::uint8_t*>(image.pixels.data());
    std::vector<std::uint8_t> pixels(first, first + image.pixels.size());
    // clang-format off
    DeviceCalls::run([&] { getDevice().replaceTexture(changed, Image(DeviceCalls::toInt(image.width), DeviceCalls::toInt(image.height), std::move(pixels))); });
    // clang-format on
}

// The frame takes the callback first, so every refusal hands the buffer back to the plugin.
TexturesClient::ImportState TexturesService::importImage(HaylenHandle texture, const gpu::PlatformFrame& frame, HaylenCallback released) {
    // clang-format off
    gpu::Device::ExternalFrame made = gpu::PlatformFrames::make(frame, [callback = core::ContractCallback(released), handle = frame.handle] {
        letGo(callback, handle);
    });
    // clang-format on

    const std::shared_ptr<Texture>* shown = textures.find(texture);
    if (shown == nullptr) {
        made.release();
        static_cast<void>(get(texture));
    }

    Device& device = getDevice();
    // clang-format off
    DeviceCalls::run([&] { device.replaceTexture(**shown, std::move(made)); });
    // clang-format on
    return device.getGpu().getApi() == gpu::Api::WebGl2 ? TexturesClient::ImportState::Copied : TexturesClient::ImportState::Shared;
}

void TexturesService::letGo(const core::ContractCallback& callback, std::uint64_t handle) noexcept {
    if (!callback.isPresent()) {
        return;
    }

    // clang-format off
    platform::BoundaryGuard::run("haylen.graphics.Textures.importImage", [&] {
        const HaylenGraphicsTexturesReleased arguments = TexturesClient::Released::toC({.handle = handle});
        callback.invoke(arguments.header);
    });
    // clang-format on
}

TexturesClient::Description TexturesService::describe(HaylenHandle texture) {
    const Texture& described = get(texture);
    const TextureResource& resource = *described.getResource();
    TexturesClient::Usage usage = TexturesClient::Usage::Fixed;
    if (resource.isStorage()) {
        usage = TexturesClient::Usage::Storage;
    } else if (resource.getViewed().isDynamic()) {
        usage = TexturesClient::Usage::Dynamic;
    }

    return {
        .type = described.getType(),
        .width = static_cast<std::uint32_t>(described.getWidth()),
        .height = static_cast<std::uint32_t>(described.getHeight()),
        .layers = static_cast<std::uint32_t>(described.getLayers()),
        .depth = static_cast<std::uint32_t>(described.getDepth()),
        .mipLevels = static_cast<std::uint32_t>(described.getMipLevels()),
        .format = described.getFormat(),
        .colorSpace = core::ContractEnums::convert<TexturesClient::ColorSpace>(described.getColorSpace(), "color space"),
        .usage = usage,
        .view = described.isView(),
        .emptied = resource.isEmptied(),
        .opaque = described.isOpaque(),
        .label = described.getLabel(),
    };
}

std::uint64_t TexturesService::getGpuImage(HaylenHandle texture) {
    return get(texture).getResource()->getImage().id;
}

void TexturesService::setLabel(HaylenHandle texture, std::string_view label) {
    getDevice().setTextureLabel(get(texture), label);
}

HaylenInstance TexturesService::getInstance(HaylenHandle texture) {
    static_cast<void>(get(texture));
    return {.type = engine->getTypes().get<Texture>().getId(), .pointer = textures.find(texture)->get()};
}

HaylenHandle TexturesService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Texture>().getId() || !static_cast<const Texture*>(instance.pointer)->isValid()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no texture of the engine. Hand over an object of the registered type \"Texture\".");
    }

    return add(*static_cast<const Texture*>(instance.pointer), owner);
}

void TexturesService::release(HaylenHandle texture) {
    textures.remove(texture, std::format("The texture {}", texture));
}

} // namespace haylen::graphics
