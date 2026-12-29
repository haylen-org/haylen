// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `3e1db046c345755e88ab05fa55d176a133e2ba4b22a1b9d3acbc70dd7043a94e`.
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
#include "haylen/gpu/PixelLayout.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.Readbacks`, which calls the table of its provider. The pixels of textures and render targets back on the CPU, such as for a file, a test or a network stream. A read copies what the frame that asks for it leaves in the image, and its callback runs on the frame thread in a later frame, once the GPU finished the copy, so no read holds a frame up.
class ReadbacksClient final {
  public:
    // How a read ended.
    enum class Outcome : std::uint32_t {
        Completed,
        Failed,
    };

    // The part of a texture that a read copies.
    struct Layer {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_READBACKS_LAYER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Readbacks.Layer";

        std::uint32_t mipLevel{};
        std::uint32_t layer{};
        haylen::gpu::PixelLayout layout{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsReadbacksLayer toC(const Layer& value) noexcept {
            HaylenGraphicsReadbacksLayer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mipLevel = value.mipLevel;
            result.layer = value.layer;
            result.layout = static_cast<std::uint32_t>(value.layout);
            return result;
        }
        [[nodiscard]] static Layer fromC(const HaylenGraphicsReadbacksLayer& value) noexcept {
            Layer result;
            result.mipLevel = value.mipLevel;
            result.layer = value.layer;
            result.layout = static_cast<haylen::gpu::PixelLayout>(value.layout);
            result.next = value.header.next;
            return result;
        }
    };

    // How a read ended, with the pixels that it brought.
    struct Pixels {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_READBACKS_PIXELS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Readbacks.Pixels";

        ReadbacksClient::Outcome outcome{};
        std::uint32_t width{};
        std::uint32_t height{};
        haylen::gpu::PixelLayout layout{};
        std::span<const std::byte> pixels{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsReadbacksPixels toC(const Pixels& value) noexcept {
            HaylenGraphicsReadbacksPixels result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.width = value.width;
            result.height = value.height;
            result.layout = static_cast<std::uint32_t>(value.layout);
            result.pixels = haylen::core::ContractValues::toC(value.pixels);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Pixels fromC(const HaylenGraphicsReadbacksPixels& value) noexcept {
            Pixels result;
            result.outcome = static_cast<ReadbacksClient::Outcome>(value.outcome);
            result.width = value.width;
            result.height = value.height;
            result.layout = static_cast<haylen::gpu::PixelLayout>(value.layout);
            result.pixels = haylen::core::ContractValues::fromC(value.pixels);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.Readbacks";

    ReadbacksClient() = default;
    explicit ReadbacksClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsReadbacksTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void readTexture(HaylenHandle texture, const ReadbacksClient::Layer& layer, HaylenOwner owner, HaylenCallback read) const {
        const HaylenGraphicsReadbacksLayer layerValue = ReadbacksClient::Layer::toC(layer);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readTexture(self, texture, &layerValue, owner, read, failure.getError());
        failure.check(code, kName, "readTexture");
    }

    void readTarget(HaylenHandle target, haylen::gpu::PixelLayout layout, HaylenOwner owner, HaylenCallback read) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readTarget(self, target, static_cast<std::uint32_t>(layout), owner, read, failure.getError());
        failure.check(code, kName, "readTarget");
    }

  private:
    const HaylenGraphicsReadbacksTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::ReadbacksClient::Outcome> : EnumTable<haylen::graphics::ReadbacksClient::Outcome> {
    static constexpr std::array<Entry, 2> kNames{{{"completed", Value::Completed}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
