// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `13c8ec21fff77d6200f565e1822f5040118508e262ecc3a5ef78ce7b93513cdf`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/BorderColor.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/gpu/TextureType.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.Textures`, which calls the table of its provider. The textures of plugins, which the UI, 2D, the materials of 3D and the shaders sample as they sample any other texture. Each one lives until it is released or its owner ends, and as long as something that draws still holds it. Its handle stays valid when another GPU device replaces a lost one. A texture then comes back with the pixels it was made of, unless `discardContent` let go of them, while a dynamic texture and a storage texture come back empty. A plugin hears of it through the event `GraphicsRestored` of `haylen.core.Events` and asks `describe` whether its texture is `emptied`, which stays so until new pixels cover the whole texture.
class TexturesClient final {
  public:
    // How the pixels of a texture change.
    enum class Usage : std::uint32_t {
        Fixed,
        Dynamic,
        Storage,
    };

    // How a lookup reads a texture between its pixels.
    enum class Filter : std::uint32_t {
        Automatic,
        Nearest,
        Linear,
    };

    // What a lookup reads outside a texture along an axis.
    enum class Wrap : std::uint32_t {
        Clamp,
        Repeat,
        Mirror,
        Border,
    };

    // What the values of a texture are.
    enum class ColorSpace : std::uint32_t {
        Automatic,
        Srgb,
        DisplayP3,
        Linear,
    };

    // Whether a texture keeps smaller copies of itself, which a draw smaller than the texture samples.
    enum class Mipmaps : std::uint32_t {
        Automatic,
        None,
        Keep,
    };

    // How the colors of a KTX2 file in a format of sRGB reach the shaders.
    enum class ImageSampling : std::uint32_t {
        Encoded,
        Decoded,
    };

    // How a decode ended.
    enum class Outcome : std::uint32_t {
        Completed,
        Failed,
    };

    // How the pixels of an imported frame reached the GPU.
    enum class ImportState : std::uint32_t {
        Shared,
        Copied,
    };

    // How a texture samples and what the engine keeps of it. A struct of zeros is the default of the engine: hard pixels, clamped at the edges.
    struct Settings {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_SETTINGS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.Settings";

        TexturesClient::Filter filter{};
        TexturesClient::Filter minFilter{};
        TexturesClient::Filter mipFilter{};
        TexturesClient::Wrap wrapU{};
        TexturesClient::Wrap wrapV{};
        TexturesClient::Wrap wrapW{};
        haylen::gpu::BorderColor borderColor{};
        TexturesClient::Mipmaps mipmaps{};
        std::uint32_t anisotropy{};
        float lodBias{};
        float minLod{};
        float maxLod{};
        TexturesClient::ColorSpace colorSpace{};
        bool discardContent{};
        bool quietLoss{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesSettings toC(const Settings& value) noexcept {
            HaylenGraphicsTexturesSettings result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.filter = static_cast<std::uint32_t>(value.filter);
            result.minFilter = static_cast<std::uint32_t>(value.minFilter);
            result.mipFilter = static_cast<std::uint32_t>(value.mipFilter);
            result.wrapU = static_cast<std::uint32_t>(value.wrapU);
            result.wrapV = static_cast<std::uint32_t>(value.wrapV);
            result.wrapW = static_cast<std::uint32_t>(value.wrapW);
            result.borderColor = static_cast<std::uint32_t>(value.borderColor);
            result.mipmaps = static_cast<std::uint32_t>(value.mipmaps);
            result.anisotropy = value.anisotropy;
            result.lodBias = value.lodBias;
            result.minLod = value.minLod;
            result.maxLod = value.maxLod;
            result.colorSpace = static_cast<std::uint32_t>(value.colorSpace);
            result.discardContent = value.discardContent;
            result.quietLoss = value.quietLoss;
            return result;
        }
        [[nodiscard]] static Settings fromC(const HaylenGraphicsTexturesSettings& value) noexcept {
            Settings result;
            result.filter = static_cast<TexturesClient::Filter>(value.filter);
            result.minFilter = static_cast<TexturesClient::Filter>(value.minFilter);
            result.mipFilter = static_cast<TexturesClient::Filter>(value.mipFilter);
            result.wrapU = static_cast<TexturesClient::Wrap>(value.wrapU);
            result.wrapV = static_cast<TexturesClient::Wrap>(value.wrapV);
            result.wrapW = static_cast<TexturesClient::Wrap>(value.wrapW);
            result.borderColor = static_cast<haylen::gpu::BorderColor>(value.borderColor);
            result.mipmaps = static_cast<TexturesClient::Mipmaps>(value.mipmaps);
            result.anisotropy = value.anisotropy;
            result.lodBias = value.lodBias;
            result.minLod = value.minLod;
            result.maxLod = value.maxLod;
            result.colorSpace = static_cast<TexturesClient::ColorSpace>(value.colorSpace);
            result.discardContent = value.discardContent;
            result.quietLoss = value.quietLoss;
            result.next = value.header.next;
            return result;
        }
    };

    // What a texture is made of. Levels fill it with pixels, and without levels every pixel takes the color `fill`.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.Options";

        haylen::gpu::TextureType type{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t layers{};
        std::uint32_t depth{};
        haylen::gpu::PixelFormat format{};
        std::span<const HaylenBytes> levels{};
        haylen::math::Color fill{0.0F, 0.0F, 0.0F, 0.0F};
        TexturesClient::Usage usage{};
        TexturesClient::Settings settings{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesOptions toC(const Options& value) noexcept {
            HaylenGraphicsTexturesOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.width = value.width;
            result.height = value.height;
            result.layers = value.layers;
            result.depth = value.depth;
            result.format = static_cast<std::uint32_t>(value.format);
            result.levels = value.levels.data();
            result.levelsCount = value.levels.size();
            result.fill = haylen::core::ContractValues::toC(value.fill);
            result.usage = static_cast<std::uint32_t>(value.usage);
            result.settings = TexturesClient::Settings::toC(value.settings);
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphicsTexturesOptions& value) noexcept {
            Options result;
            result.type = static_cast<haylen::gpu::TextureType>(value.type);
            result.width = value.width;
            result.height = value.height;
            result.layers = value.layers;
            result.depth = value.depth;
            result.format = static_cast<haylen::gpu::PixelFormat>(value.format);
            result.levels = value.levelsCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.levels, value.levelsCount);
            result.fill = haylen::core::ContractValues::fromC(value.fill);
            result.usage = static_cast<TexturesClient::Usage>(value.usage);
            result.settings = TexturesClient::Settings::fromC(value.settings);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    // How `decode` makes a texture of an image file.
    struct DecodeOptions {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_DECODE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.DecodeOptions";

        TexturesClient::Settings settings{};
        TexturesClient::ImageSampling sampling{};
        TexturesClient::Usage usage{};
        HaylenHandle into{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesDecodeOptions toC(const DecodeOptions& value) noexcept {
            HaylenGraphicsTexturesDecodeOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.settings = TexturesClient::Settings::toC(value.settings);
            result.sampling = static_cast<std::uint32_t>(value.sampling);
            result.usage = static_cast<std::uint32_t>(value.usage);
            result.into = value.into;
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static DecodeOptions fromC(const HaylenGraphicsTexturesDecodeOptions& value) noexcept {
            DecodeOptions result;
            result.settings = TexturesClient::Settings::fromC(value.settings);
            result.sampling = static_cast<TexturesClient::ImageSampling>(value.sampling);
            result.usage = static_cast<TexturesClient::Usage>(value.usage);
            result.into = value.into;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    // How a decode ended.
    struct Decoded {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_DECODED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.Decoded";

        TexturesClient::Outcome outcome{};
        HaylenHandle texture{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesDecoded toC(const Decoded& value) noexcept {
            HaylenGraphicsTexturesDecoded result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.texture = value.texture;
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Decoded fromC(const HaylenGraphicsTexturesDecoded& value) noexcept {
            Decoded result;
            result.outcome = static_cast<TexturesClient::Outcome>(value.outcome);
            result.texture = value.texture;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The range of a texture that a view shows.
    struct ViewOptions {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_VIEW_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.ViewOptions";

        haylen::gpu::TextureType type{};
        std::uint32_t mipLevel{};
        std::uint32_t mipLevels{};
        std::uint32_t layer{};
        std::uint32_t layers{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesViewOptions toC(const ViewOptions& value) noexcept {
            HaylenGraphicsTexturesViewOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.mipLevel = value.mipLevel;
            result.mipLevels = value.mipLevels;
            result.layer = value.layer;
            result.layers = value.layers;
            return result;
        }
        [[nodiscard]] static ViewOptions fromC(const HaylenGraphicsTexturesViewOptions& value) noexcept {
            ViewOptions result;
            result.type = static_cast<haylen::gpu::TextureType>(value.type);
            result.mipLevel = value.mipLevel;
            result.mipLevels = value.mipLevels;
            result.layer = value.layer;
            result.layers = value.layers;
            result.next = value.header.next;
            return result;
        }
    };

    // New pixels for a region of one layer of a dynamic texture.
    struct Update {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_UPDATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.Update";

        std::uint32_t layer{};
        std::uint32_t x{};
        std::uint32_t y{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t rowBytes{};
        std::span<const std::byte> pixels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesUpdate toC(const Update& value) noexcept {
            HaylenGraphicsTexturesUpdate result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.layer = value.layer;
            result.x = value.x;
            result.y = value.y;
            result.width = value.width;
            result.height = value.height;
            result.rowBytes = value.rowBytes;
            result.pixels = haylen::core::ContractValues::toC(value.pixels);
            return result;
        }
        [[nodiscard]] static Update fromC(const HaylenGraphicsTexturesUpdate& value) noexcept {
            Update result;
            result.layer = value.layer;
            result.x = value.x;
            result.y = value.y;
            result.width = value.width;
            result.height = value.height;
            result.rowBytes = value.rowBytes;
            result.pixels = haylen::core::ContractValues::fromC(value.pixels);
            result.next = value.header.next;
            return result;
        }
    };

    // An image of pixels in `rgba8`.
    struct Image {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_IMAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.Image";

        std::uint32_t width{};
        std::uint32_t height{};
        std::span<const std::byte> pixels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesImage toC(const Image& value) noexcept {
            HaylenGraphicsTexturesImage result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.pixels = haylen::core::ContractValues::toC(value.pixels);
            return result;
        }
        [[nodiscard]] static Image fromC(const HaylenGraphicsTexturesImage& value) noexcept {
            Image result;
            result.width = value.width;
            result.height = value.height;
            result.pixels = haylen::core::ContractValues::fromC(value.pixels);
            result.next = value.header.next;
            return result;
        }
    };

    // The buffer of a frame that the engine let go of, which `importImage` reports.
    struct Released {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_RELEASED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.Released";

        std::uint64_t handle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesReleased toC(const Released& value) noexcept {
            HaylenGraphicsTexturesReleased result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.handle = value.handle;
            return result;
        }
        [[nodiscard]] static Released fromC(const HaylenGraphicsTexturesReleased& value) noexcept {
            Released result;
            result.handle = value.handle;
            result.next = value.header.next;
            return result;
        }
    };

    // What a texture is now.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_TEXTURES_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Textures.Description";

        haylen::gpu::TextureType type{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t layers{};
        std::uint32_t depth{};
        std::uint32_t mipLevels{};
        haylen::gpu::PixelFormat format{};
        TexturesClient::ColorSpace colorSpace{};
        TexturesClient::Usage usage{};
        bool view{};
        bool emptied{};
        bool opaque{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsTexturesDescription toC(const Description& value) noexcept {
            HaylenGraphicsTexturesDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.width = value.width;
            result.height = value.height;
            result.layers = value.layers;
            result.depth = value.depth;
            result.mipLevels = value.mipLevels;
            result.format = static_cast<std::uint32_t>(value.format);
            result.colorSpace = static_cast<std::uint32_t>(value.colorSpace);
            result.usage = static_cast<std::uint32_t>(value.usage);
            result.view = value.view;
            result.emptied = value.emptied;
            result.opaque = value.opaque;
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenGraphicsTexturesDescription& value) noexcept {
            Description result;
            result.type = static_cast<haylen::gpu::TextureType>(value.type);
            result.width = value.width;
            result.height = value.height;
            result.layers = value.layers;
            result.depth = value.depth;
            result.mipLevels = value.mipLevels;
            result.format = static_cast<haylen::gpu::PixelFormat>(value.format);
            result.colorSpace = static_cast<TexturesClient::ColorSpace>(value.colorSpace);
            result.usage = static_cast<TexturesClient::Usage>(value.usage);
            result.view = value.view;
            result.emptied = value.emptied;
            result.opaque = value.opaque;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.Textures";

    TexturesClient() = default;
    explicit TexturesClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsTexturesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const TexturesClient::Options& options) const {
        const HaylenGraphicsTexturesOptions optionsValue = TexturesClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void decode(varn_dataview* encoded, const TexturesClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) const {
        const HaylenGraphicsTexturesDecodeOptions optionsValue = TexturesClient::DecodeOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, encoded, &optionsValue, owner, decoded, failure.getError());
        failure.check(code, kName, "decode");
    }

    [[nodiscard]] HaylenHandle createView(HaylenOwner owner, HaylenHandle texture, const TexturesClient::ViewOptions& options) const {
        const HaylenGraphicsTexturesViewOptions optionsValue = TexturesClient::ViewOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createView(self, owner, texture, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createView");
        return result;
    }

    void update(HaylenHandle texture, const TexturesClient::Update& update) const {
        const HaylenGraphicsTexturesUpdate updateValue = TexturesClient::Update::toC(update);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, texture, &updateValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void replace(HaylenHandle texture, const TexturesClient::Image& image) const {
        const HaylenGraphicsTexturesImage imageValue = TexturesClient::Image::toC(image);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->replace(self, texture, &imageValue, failure.getError());
        failure.check(code, kName, "replace");
    }

    [[nodiscard]] TexturesClient::ImportState importImage(HaylenHandle texture, const haylen::gpu::PlatformFrame& frame, HaylenCallback released) const {
        const HaylenGpuPlatformFrame frameValue = haylen::gpu::PlatformFrame::toC(frame);
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->importImage(self, texture, &frameValue, released, &result, failure.getError());
        failure.check(code, kName, "importImage");
        return static_cast<TexturesClient::ImportState>(result);
    }

    [[nodiscard]] TexturesClient::Description describe(HaylenHandle texture) const {
        HaylenGraphicsTexturesDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, texture, &result, failure.getError());
        failure.check(code, kName, "describe");
        return TexturesClient::Description::fromC(result);
    }

    [[nodiscard]] std::uint64_t getGpuImage(HaylenHandle texture) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGpuImage(self, texture, &result, failure.getError());
        failure.check(code, kName, "getGpuImage");
        return result;
    }

    void setLabel(HaylenHandle texture, std::string_view label) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLabel(self, texture, haylen::core::ContractValues::toC(label), failure.getError());
        failure.check(code, kName, "setLabel");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle texture) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, texture, &result, failure.getError());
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

    void release(HaylenHandle texture) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, texture, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenGraphicsTexturesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::TexturesClient::Usage> : EnumTable<haylen::graphics::TexturesClient::Usage> {
    static constexpr std::array<Entry, 3> kNames{{{"fixed", Value::Fixed}, {"dynamic", Value::Dynamic}, {"storage", Value::Storage}}};
};

template <> struct EnumNames<haylen::graphics::TexturesClient::Filter> : EnumTable<haylen::graphics::TexturesClient::Filter> {
    static constexpr std::array<Entry, 3> kNames{{{"automatic", Value::Automatic}, {"nearest", Value::Nearest}, {"linear", Value::Linear}}};
};

template <> struct EnumNames<haylen::graphics::TexturesClient::Wrap> : EnumTable<haylen::graphics::TexturesClient::Wrap> {
    static constexpr std::array<Entry, 4> kNames{{{"clamp", Value::Clamp}, {"repeat", Value::Repeat}, {"mirror", Value::Mirror}, {"border", Value::Border}}};
};

template <> struct EnumNames<haylen::graphics::TexturesClient::ColorSpace> : EnumTable<haylen::graphics::TexturesClient::ColorSpace> {
    static constexpr std::array<Entry, 4> kNames{{{"automatic", Value::Automatic}, {"srgb", Value::Srgb}, {"displayP3", Value::DisplayP3}, {"linear", Value::Linear}}};
};

template <> struct EnumNames<haylen::graphics::TexturesClient::Mipmaps> : EnumTable<haylen::graphics::TexturesClient::Mipmaps> {
    static constexpr std::array<Entry, 3> kNames{{{"automatic", Value::Automatic}, {"none", Value::None}, {"keep", Value::Keep}}};
};

template <> struct EnumNames<haylen::graphics::TexturesClient::ImageSampling> : EnumTable<haylen::graphics::TexturesClient::ImageSampling> {
    static constexpr std::array<Entry, 2> kNames{{{"encoded", Value::Encoded}, {"decoded", Value::Decoded}}};
};

template <> struct EnumNames<haylen::graphics::TexturesClient::Outcome> : EnumTable<haylen::graphics::TexturesClient::Outcome> {
    static constexpr std::array<Entry, 2> kNames{{{"completed", Value::Completed}, {"failed", Value::Failed}}};
};

template <> struct EnumNames<haylen::graphics::TexturesClient::ImportState> : EnumTable<haylen::graphics::TexturesClient::ImportState> {
    static constexpr std::array<Entry, 2> kNames{{{"shared", Value::Shared}, {"copied", Value::Copied}}};
};

} // namespace haylen::core
