#include "graphics/RenderTargetsService.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "graphics/TexturesService.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

void RenderTargetsService::start(core::Engine& owner, TexturesService& texturesOfTargets) noexcept {
    engine = &owner;
    textures = &texturesOfTargets;
}

void RenderTargetsService::stop() {
    targets.clear();
}

Device& RenderTargetsService::getDevice() const noexcept {
    return engine->getGraphics();
}

const RenderTarget& RenderTargetsService::get(HaylenHandle target) const {
    const std::shared_ptr<RenderTarget>* found = targets.find(target);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The render target {} was released or its owner ended.", target));
    }

    return **found;
}

HaylenHandle RenderTargetsService::add(const RenderTarget& target, HaylenOwner owner) {
    return targets.add(std::make_shared<RenderTarget>(target), core::Owners(engine->getKernel()).toLifetime(owner));
}

HaylenHandle RenderTargetsService::create(HaylenOwner owner, const RenderTargetsClient::Options& options) {
    const RenderTarget::Options attachments = toAttachments(options);
    const Texture::Options settings = TexturesService::toOptions(options.settings);
    if (settings.colorSpace == Texture::ColorSpace::DisplayP3) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The textures of a render target hold colors of sRGB or linear values.");
    }

    // clang-format off
    return add(DeviceCalls::run([&] { return getDevice().createRenderTarget(DeviceCalls::toInt(options.width), DeviceCalls::toInt(options.height), settings, attachments); }), owner);
    // clang-format on
}

RenderTarget::Options RenderTargetsService::toAttachments(const RenderTargetsClient::Options& options) {
    RenderTarget::Options made;
    if (!options.colorFormats.empty()) {
        made.colorFormats.clear();
        made.colorFormats.reserve(options.colorFormats.size());
        for (const std::uint32_t color : options.colorFormats) {
            made.colorFormats.push_back(core::ContractEnums::convert<gpu::PixelFormat>(static_cast<gpu::PixelFormat>(color), "pixel format"));
        }
    }

    if (options.depth) {
        made.depthFormat = core::ContractEnums::convert<gpu::PixelFormat>(options.depthFormat, "pixel format");
    }

    made.sampleCount = std::max(DeviceCalls::toInt(options.sampleCount), 1);
    made.depthTexture = options.depthTexture;
    made.depthResolve = core::ContractEnums::convert<gpu::Device::DepthResolve>(options.depthResolve, "resolve of a depth");
    made.memoryless = options.memoryless;
    made.announcesLoss = !options.quietLoss;
    return made;
}

// The device reads the image of the plugin through its graphics API, which alone knows its real size and format, so an image unlike its description fails there.
HaylenHandle RenderTargetsService::importImages(HaylenOwner owner, const RenderTargetsClient::External& images) {
    RenderTarget::External external{.color = toExternal(images.color)};
    if (images.depth.handle != 0) {
        external.depth = toExternal(images.depth);
    }

    try {
        // clang-format off
        return add(DeviceCalls::run([&] { return getDevice().importRenderTarget(external); }), owner);
        // clang-format on
    } catch (const gpu::ContractError&) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The graphics API takes no image of the size, the layers and the format of the description from the handle. Describe the image as it was made, with a usage that passes draw into.");
    }
}

gpu::Device::ExternalImage RenderTargetsService::toExternal(const RenderTargetsClient::ExternalImage& image) {
    return {
        .kind = core::ContractEnums::convert<gpu::Device::ExternalImage::Kind>(image.kind, "kind of an image"),
        .handle = image.handle,
        .width = DeviceCalls::toInt(image.width),
        .height = DeviceCalls::toInt(image.height),
        .layer = DeviceCalls::toInt(image.layer),
        .layers = std::max(DeviceCalls::toInt(image.layers), 1),
        .format = core::ContractEnums::convert<gpu::PixelFormat>(image.format, "pixel format"),
        .foveation = image.foveation,
    };
}

const Texture& RenderTargetsService::getSampled(HaylenHandle target, std::uint32_t color) const {
    const RenderTarget& found = get(target);
    if (found.isImported()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The render target draws into the images of its plugin, which no draw of the engine samples.");
    }

    // clang-format off
    return DeviceCalls::run([&]() -> const Texture& { return found.getTexture(color); });
    // clang-format on
}

HaylenHandle RenderTargetsService::getTexture(HaylenHandle target, std::uint32_t color, HaylenOwner owner) {
    return textures->add(getSampled(target, color), owner);
}

HaylenHandle RenderTargetsService::getDepthTexture(HaylenHandle target, HaylenOwner owner) {
    const Texture& depth = get(target).getDepthTexture();
    if (!depth.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The render target keeps no texture of its depth. Make it with \"depth\" and \"depthTexture\".");
    }

    return textures->add(depth, owner);
}

void RenderTargetsService::generateMipmaps(HaylenHandle target) {
    const RenderTarget& filled = get(target);
    // clang-format off
    DeviceCalls::run([&] { getDevice().generateMipmaps(filled); });
    // clang-format on
}

RenderTargetsClient::Description RenderTargetsService::describe(HaylenHandle target) {
    const RenderTarget& described = get(target);
    const RenderTarget::Options& options = described.getOptions();
    return {
        .width = static_cast<std::uint32_t>(described.getWidth()),
        .height = static_cast<std::uint32_t>(described.getHeight()),
        .colorCount = static_cast<std::uint32_t>(described.getColorCount()),
        .sampleCount = static_cast<std::uint32_t>(options.sampleCount),
        .depth = options.depthFormat.has_value(),
        .depthTexture = described.getDepthTexture().isValid(),
        .emptied = described.getTexture().getResource()->isEmptied(),
    };
}

std::uint64_t RenderTargetsService::getGpuImage(HaylenHandle target, std::uint32_t color) {
    return getSampled(target, color).getResource()->getImage().id;
}

std::uint64_t RenderTargetsService::getColorAttachment(HaylenHandle target, std::uint32_t color) {
    const RenderTarget& drawn = get(target);
    // clang-format off
    return DeviceCalls::run([&] { return drawn.getColorAttachment(color).id; });
    // clang-format on
}

std::uint64_t RenderTargetsService::getDepthAttachment(HaylenHandle target) {
    return get(target).getDepthAttachment().id;
}

HaylenInstance RenderTargetsService::getInstance(HaylenHandle target) {
    static_cast<void>(get(target));
    return {.type = engine->getTypes().get<RenderTarget>().getId(), .pointer = targets.find(target)->get()};
}

HaylenHandle RenderTargetsService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<RenderTarget>().getId() || !static_cast<const RenderTarget*>(instance.pointer)->isValid()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no render target of the engine. Hand over an object of the registered type \"RenderTarget\".");
    }

    return add(*static_cast<const RenderTarget*>(instance.pointer), owner);
}

void RenderTargetsService::release(HaylenHandle target) {
    targets.remove(target, std::format("The render target {}", target));
}

} // namespace haylen::graphics
