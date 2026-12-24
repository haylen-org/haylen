// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `2b48ed4586a5bf31b944a7bf04779ef0864c8534ab210e2538b0f9992c9e84ef`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/graphics/TexturesClient.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.RenderTargets`, which calls the table of its provider. The render targets of plugins, images that passes draw into and that draws sample later, each with up to four colors and an optional depth. A target lives until it is released or its owner ends, and its textures as long as something still samples them. After another GPU device replaced a lost one, its handle stays valid and it comes back empty, as `describe` tells with `emptied` until something draws into it again.
class RenderTargetsClient final {
  public:
    // How the samples of a depth become the one value of its texture.
    enum class DepthResolve : std::uint32_t {
        SampleZero,
        Min,
        Max,
    };

    // What the handle of an image of the graphics API names.
    enum class ImageKind : std::uint32_t {
        Texture,
        Cube,
        Framebuffer,
    };

    // The images of a render target.
    struct Options {
        std::uint32_t width{};
        std::uint32_t height{};
        std::span<const uint32_t> colors{};
        bool depth{};
        haylen::gpu::PixelFormat depthFormat{};
        bool depthTexture{};
        RenderTargetsClient::DepthResolve depthResolve{};
        std::uint32_t samples{};
        bool memoryless{};
        bool quietLoss{};
        TexturesClient::Settings settings{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsRenderTargetsOptions toC(const Options& value) noexcept {
            HaylenGraphicsRenderTargetsOptions result{};
            result.header.type = HAYLEN_GRAPHICS_RENDER_TARGETS_OPTIONS_TYPE;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            result.depth = value.depth;
            result.depthFormat = static_cast<std::uint32_t>(value.depthFormat);
            result.depthTexture = value.depthTexture;
            result.depthResolve = static_cast<std::uint32_t>(value.depthResolve);
            result.samples = value.samples;
            result.memoryless = value.memoryless;
            result.quietLoss = value.quietLoss;
            result.settings = TexturesClient::Settings::toC(value.settings);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphicsRenderTargetsOptions& value) noexcept {
            Options result;
            result.width = value.width;
            result.height = value.height;
            result.colors = value.colorsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.colors, value.colorsCount);
            result.depth = value.depth;
            result.depthFormat = static_cast<haylen::gpu::PixelFormat>(value.depthFormat);
            result.depthTexture = value.depthTexture;
            result.depthResolve = static_cast<RenderTargetsClient::DepthResolve>(value.depthResolve);
            result.samples = value.samples;
            result.memoryless = value.memoryless;
            result.quietLoss = value.quietLoss;
            result.settings = TexturesClient::Settings::fromC(value.settings);
            result.next = value.header.next;
            return result;
        }
    };

    // An image of the graphics API that something outside the engine owns.
    struct ExternalImage {
        RenderTargetsClient::ImageKind kind{};
        std::uint64_t handle{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t layer{};
        std::uint32_t layers{};
        haylen::gpu::PixelFormat format{};
        std::uint64_t foveation{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsRenderTargetsExternalImage toC(const ExternalImage& value) noexcept {
            HaylenGraphicsRenderTargetsExternalImage result{};
            result.header.type = HAYLEN_GRAPHICS_RENDER_TARGETS_EXTERNAL_IMAGE_TYPE;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.handle = value.handle;
            result.width = value.width;
            result.height = value.height;
            result.layer = value.layer;
            result.layers = value.layers;
            result.format = static_cast<std::uint32_t>(value.format);
            result.foveation = value.foveation;
            return result;
        }
        [[nodiscard]] static ExternalImage fromC(const HaylenGraphicsRenderTargetsExternalImage& value) noexcept {
            ExternalImage result;
            result.kind = static_cast<RenderTargetsClient::ImageKind>(value.kind);
            result.handle = value.handle;
            result.width = value.width;
            result.height = value.height;
            result.layer = value.layer;
            result.layers = value.layers;
            result.format = static_cast<haylen::gpu::PixelFormat>(value.format);
            result.foveation = value.foveation;
            result.next = value.header.next;
            return result;
        }
    };

    // The images of an owner outside the engine that a target draws into.
    struct External {
        RenderTargetsClient::ExternalImage color{};
        RenderTargetsClient::ExternalImage depth{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsRenderTargetsExternal toC(const External& value) noexcept {
            HaylenGraphicsRenderTargetsExternal result{};
            result.header.type = HAYLEN_GRAPHICS_RENDER_TARGETS_EXTERNAL_TYPE;
            result.header.next = value.next;
            result.color = RenderTargetsClient::ExternalImage::toC(value.color);
            result.depth = RenderTargetsClient::ExternalImage::toC(value.depth);
            return result;
        }
        [[nodiscard]] static External fromC(const HaylenGraphicsRenderTargetsExternal& value) noexcept {
            External result;
            result.color = RenderTargetsClient::ExternalImage::fromC(value.color);
            result.depth = RenderTargetsClient::ExternalImage::fromC(value.depth);
            result.next = value.header.next;
            return result;
        }
    };

    // What a render target is now.
    struct Description {
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t colors{};
        std::uint32_t samples{};
        bool depth{};
        bool depthTexture{};
        bool emptied{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsRenderTargetsDescription toC(const Description& value) noexcept {
            HaylenGraphicsRenderTargetsDescription result{};
            result.header.type = HAYLEN_GRAPHICS_RENDER_TARGETS_DESCRIPTION_TYPE;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.colors = value.colors;
            result.samples = value.samples;
            result.depth = value.depth;
            result.depthTexture = value.depthTexture;
            result.emptied = value.emptied;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenGraphicsRenderTargetsDescription& value) noexcept {
            Description result;
            result.width = value.width;
            result.height = value.height;
            result.colors = value.colors;
            result.samples = value.samples;
            result.depth = value.depth;
            result.depthTexture = value.depthTexture;
            result.emptied = value.emptied;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.RenderTargets";

    RenderTargetsClient() = default;
    explicit RenderTargetsClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsRenderTargetsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const RenderTargetsClient::Options& options) const {
        const HaylenGraphicsRenderTargetsOptions optionsValue = RenderTargetsClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle importImages(HaylenOwner owner, const RenderTargetsClient::External& images) const {
        const HaylenGraphicsRenderTargetsExternal imagesValue = RenderTargetsClient::External::toC(images);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->importImages(self, owner, &imagesValue, &result, failure.getError());
        failure.check(code, kName, "importImages");
        return result;
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle target, std::uint32_t color, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTexture(self, target, color, owner, &result, failure.getError());
        failure.check(code, kName, "getTexture");
        return result;
    }

    [[nodiscard]] HaylenHandle getDepthTexture(HaylenHandle target, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDepthTexture(self, target, owner, &result, failure.getError());
        failure.check(code, kName, "getDepthTexture");
        return result;
    }

    void generateMipmaps(HaylenHandle target) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->generateMipmaps(self, target, failure.getError());
        failure.check(code, kName, "generateMipmaps");
    }

    [[nodiscard]] RenderTargetsClient::Description describe(HaylenHandle target) const {
        HaylenGraphicsRenderTargetsDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, target, &result, failure.getError());
        failure.check(code, kName, "describe");
        return RenderTargetsClient::Description::fromC(result);
    }

    [[nodiscard]] std::uint64_t getGpuImage(HaylenHandle target, std::uint32_t color) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGpuImage(self, target, color, &result, failure.getError());
        failure.check(code, kName, "getGpuImage");
        return result;
    }

    [[nodiscard]] std::uint64_t getColorAttachment(HaylenHandle target, std::uint32_t color) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getColorAttachment(self, target, color, &result, failure.getError());
        failure.check(code, kName, "getColorAttachment");
        return result;
    }

    [[nodiscard]] std::uint64_t getDepthAttachment(HaylenHandle target) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDepthAttachment(self, target, &result, failure.getError());
        failure.check(code, kName, "getDepthAttachment");
        return result;
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle target) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, target, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle target) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, target, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenGraphicsRenderTargetsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::RenderTargetsClient::DepthResolve> : EnumTable<haylen::graphics::RenderTargetsClient::DepthResolve> {
    static constexpr std::array<Entry, 3> kNames{{{"sampleZero", Value::SampleZero}, {"min", Value::Min}, {"max", Value::Max}}};
};

template <> struct EnumNames<haylen::graphics::RenderTargetsClient::ImageKind> : EnumTable<haylen::graphics::RenderTargetsClient::ImageKind> {
    static constexpr std::array<Entry, 3> kNames{{{"texture", Value::Texture}, {"cube", Value::Cube}, {"framebuffer", Value::Framebuffer}}};
};

} // namespace haylen::core
