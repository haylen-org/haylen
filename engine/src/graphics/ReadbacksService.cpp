#include "graphics/ReadbacksService.hpp"

#include <span>

#include "graphics/RenderTargetsService.hpp"
#include "graphics/TexturesService.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::graphics {

void ReadbacksService::start(core::Engine& owner, const TexturesService& readTextures, const RenderTargetsService& readTargets) noexcept {
    engine = &owner;
    textures = &readTextures;
    targets = &readTargets;
}

void ReadbacksService::stop() {
    lifetime.end();
    reads.clear();
}

void ReadbacksService::readTexture(HaylenHandle texture, const ReadbacksClient::Layer& layer, HaylenOwner owner, HaylenCallback read) {
    // clang-format off
    reads.begin(read, core::Owners(engine->getKernel()), owner, [&](HaylenHandle waiting) {
        core::PendingCallbacks::require(read, "Readbacks.readTexture");
        const Texture& source = textures->get(texture);
        const Device::TextureLayer place{.mipLevel = DeviceCalls::toInt(layer.mipLevel), .layer = DeviceCalls::toInt(layer.layer)};
        const auto layout = core::ContractEnums::convert<gpu::PixelLayout>(layer.layout, "layout of pixels");
        Device& device = engine->getGraphics();
        if (layout == gpu::PixelLayout::RgbaFloat) {
            DeviceCalls::run([&] { device.readTextureLight(source, place, receiveLight(waiting), lifetime.getLifetime()); });
        } else {
            DeviceCalls::run([&] { device.readTexture(source, place, receiveBytes(waiting), lifetime.getLifetime()); });
        }
    });
    // clang-format on
}

void ReadbacksService::readTarget(HaylenHandle target, gpu::PixelLayout layout, HaylenOwner owner, HaylenCallback read) {
    // clang-format off
    reads.begin(read, core::Owners(engine->getKernel()), owner, [&](HaylenHandle waiting) {
        core::PendingCallbacks::require(read, "Readbacks.readTarget");
        const RenderTarget& source = targets->get(target);
        const auto wanted = core::ContractEnums::convert<gpu::PixelLayout>(layout, "layout of pixels");
        Device& device = engine->getGraphics();
        if (wanted == gpu::PixelLayout::RgbaFloat) {
            DeviceCalls::run([&] { device.readTargetLight(source, receiveLight(waiting), lifetime.getLifetime()); });
        } else {
            DeviceCalls::run([&] { device.readTarget(source, receiveBytes(waiting), lifetime.getLifetime()); });
        }
    });
    // clang-format on
}

Device::ReadCallback ReadbacksService::receiveBytes(HaylenHandle callback) {
    // clang-format off
    return [this, callback](const core::Result<Image>& image) {
        const core::ContractFailure failure = core::ContractFailure::of(image);
        ReadbacksClient::Pixels pixels{.outcome = ReadbacksClient::Outcome::Failed, .layout = gpu::PixelLayout::Rgba8, .code = failure.code, .message = failure.message};
        if (image.isOk()) {
            pixels.outcome = ReadbacksClient::Outcome::Completed;
            pixels.width = static_cast<std::uint32_t>(image.getValue().getWidth());
            pixels.height = static_cast<std::uint32_t>(image.getValue().getHeight());
            pixels.pixels = std::as_bytes(image.getValue().getPixels());
        }

        reads.answer(callback, pixels);
    };
    // clang-format on
}

Device::LightReadCallback ReadbacksService::receiveLight(HaylenHandle callback) {
    // clang-format off
    return [this, callback](const core::Result<Device::TargetLight>& light) {
        const core::ContractFailure failure = core::ContractFailure::of(light);
        ReadbacksClient::Pixels pixels{.outcome = ReadbacksClient::Outcome::Failed, .layout = gpu::PixelLayout::RgbaFloat, .code = failure.code, .message = failure.message};
        if (light.isOk()) {
            pixels.outcome = ReadbacksClient::Outcome::Completed;
            pixels.width = static_cast<std::uint32_t>(light.getValue().width);
            pixels.height = static_cast<std::uint32_t>(light.getValue().height);
            pixels.pixels = std::as_bytes(std::span(light.getValue().values));
        }

        reads.answer(callback, pixels);
    };
    // clang-format on
}

} // namespace haylen::graphics
