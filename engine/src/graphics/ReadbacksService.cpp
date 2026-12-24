#include "graphics/ReadbacksService.hpp"

#include <optional>
#include <span>
#include <string>
#include <utility>

#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "graphics/DeviceCalls.hpp"
#include "graphics/RenderTargetsService.hpp"
#include "graphics/TexturesService.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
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

template <typename Start> void ReadbacksService::begin(core::ContractCallback callback, HaylenOwner owner, std::string_view function, const Start& start) {
    const HaylenHandle waiting = reads.add(std::move(callback), engine->getKernel().getLifetimes().toLifetime(owner), function);
    try {
        DeviceCalls::run([&] { start(waiting); });
    } catch (...) {
        reads.drop(waiting);
        throw;
    }
}

void ReadbacksService::readTexture(HaylenHandle texture, const ReadbacksClient::Layer& layer, HaylenOwner owner, HaylenCallback read) {
    core::ContractCallback callback(read);
    const Texture& source = textures->get(texture);
    const Device::TextureLayer place{.mipLevel = DeviceCalls::toInt(layer.mipLevel), .layer = DeviceCalls::toInt(layer.layer)};
    const auto values = core::ContractEnums::convert<ReadbacksClient::Values>(layer.values, "kind of values");
    // clang-format off
    begin(std::move(callback), owner, "Readbacks.readTexture", [&](HaylenHandle waiting) {
        Device& device = engine->getGraphics();
        if (values == ReadbacksClient::Values::Light) {
            device.readTextureLight(source, place, receiveLight(waiting), lifetime.getLifetime());
        } else {
            device.readTexture(source, place, receiveBytes(waiting), lifetime.getLifetime());
        }
    });
    // clang-format on
}

void ReadbacksService::readTarget(HaylenHandle target, ReadbacksClient::Values values, HaylenOwner owner, HaylenCallback read) {
    core::ContractCallback callback(read);
    const RenderTarget& source = targets->get(target);
    const auto wanted = core::ContractEnums::convert<ReadbacksClient::Values>(values, "kind of values");
    // clang-format off
    begin(std::move(callback), owner, "Readbacks.readTarget", [&](HaylenHandle waiting) {
        Device& device = engine->getGraphics();
        if (wanted == ReadbacksClient::Values::Light) {
            device.readTargetLight(source, receiveLight(waiting), lifetime.getLifetime());
        } else {
            device.readTarget(source, receiveBytes(waiting), lifetime.getLifetime());
        }
    });
    // clang-format on
}

Device::ReadCallback ReadbacksService::receiveBytes(HaylenHandle callback) {
    // clang-format off
    return [this, callback](const std::optional<Image>& image, const std::string& error) {
        ReadbacksClient::Pixels pixels{.outcome = ReadbacksClient::Outcome::Failed, .values = ReadbacksClient::Values::Bytes, .message = error};
        if (image) {
            pixels.outcome = ReadbacksClient::Outcome::Completed;
            pixels.width = static_cast<std::uint32_t>(image->getWidth());
            pixels.height = static_cast<std::uint32_t>(image->getHeight());
            pixels.pixels = std::as_bytes(image->getPixels());
        }

        finish(callback, pixels);
    };
    // clang-format on
}

Device::LightReadCallback ReadbacksService::receiveLight(HaylenHandle callback) {
    // clang-format off
    return [this, callback](const std::optional<Device::TargetLight>& light, const std::string& error) {
        ReadbacksClient::Pixels pixels{.outcome = ReadbacksClient::Outcome::Failed, .values = ReadbacksClient::Values::Light, .message = error};
        if (light) {
            pixels.outcome = ReadbacksClient::Outcome::Completed;
            pixels.width = static_cast<std::uint32_t>(light->width);
            pixels.height = static_cast<std::uint32_t>(light->height);
            pixels.pixels = std::as_bytes(std::span(light->values));
        }

        finish(callback, pixels);
    };
    // clang-format on
}

void ReadbacksService::finish(HaylenHandle callback, const ReadbacksClient::Pixels& pixels) {
    const HaylenGraphicsReadbacksPixels arguments = ReadbacksClient::Pixels::toC(pixels);
    reads.invoke(callback, arguments.header);
}

} // namespace haylen::graphics
