// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `b8df67fbd69cef5170271a41b9dd4bd80c30e6c8083e25d969cd5a9ef2760d74`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/PixelFormat.hpp"

namespace haylen::graphics3d {

// The client of the interface `haylen.graphics3d.EffectImages3D`, which calls the table of its provider. The images of its own that an effect or an antialiasing of a plugin draws into for the view of a frame, which the renderer keeps for the view from frame to frame, as it keeps those of the built-in effects. The effect asks for each one in every frame that uses it. An image that it stopped asking for, such as once the camera names the effect no more, leaves after 60 frames of the view, and all of them leave with the view, so an effect holds no image of a view itself. The object stays valid for the call that hands it over alone.
class EffectImages3DClient final {
  public:
    // What an image holds.
    struct Shape {
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t eyes{};
        haylen::gpu::PixelFormat format{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DEffectImages3DShape toC(const Shape& value) noexcept {
            HaylenGraphics3DEffectImages3DShape result{};
            result.header.type = HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_SHAPE_TYPE;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.eyes = value.eyes;
            result.format = static_cast<std::uint32_t>(value.format);
            return result;
        }
        [[nodiscard]] static Shape fromC(const HaylenGraphics3DEffectImages3DShape& value) noexcept {
            Shape result;
            result.width = value.width;
            result.height = value.height;
            result.eyes = value.eyes;
            result.format = static_cast<haylen::gpu::PixelFormat>(value.format);
            result.next = value.header.next;
            return result;
        }
    };

    // An image to draw into.
    struct Image {
        std::uint64_t image{};
        bool filled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DEffectImages3DImage toC(const Image& value) noexcept {
            HaylenGraphics3DEffectImages3DImage result{};
            result.header.type = HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_IMAGE_TYPE;
            result.header.next = value.next;
            result.image = value.image;
            result.filled = value.filled;
            return result;
        }
        [[nodiscard]] static Image fromC(const HaylenGraphics3DEffectImages3DImage& value) noexcept {
            Image result;
            result.image = value.image;
            result.filled = value.filled;
            result.next = value.header.next;
            return result;
        }
    };

    // Two images that take turns from frame to frame, as a history needs them.
    struct Turns {
        std::uint64_t current{};
        std::uint64_t previous{};
        bool filled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DEffectImages3DTurns toC(const Turns& value) noexcept {
            HaylenGraphics3DEffectImages3DTurns result{};
            result.header.type = HAYLEN_GRAPHICS3D_EFFECT_IMAGES3D_TURNS_TYPE;
            result.header.next = value.next;
            result.current = value.current;
            result.previous = value.previous;
            result.filled = value.filled;
            return result;
        }
        [[nodiscard]] static Turns fromC(const HaylenGraphics3DEffectImages3DTurns& value) noexcept {
            Turns result;
            result.current = value.current;
            result.previous = value.previous;
            result.filled = value.filled;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.EffectImages3D";

    EffectImages3DClient() = default;
    explicit EffectImages3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DEffectImages3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->get == nullptr) {
            return "the function \"get\"";
        }
        if (table->getTurns == nullptr) {
            return "the function \"getTurns\"";
        }
        if (table->getLast == nullptr) {
            return "the function \"getLast\"";
        }
        return {};
    }

    [[nodiscard]] EffectImages3DClient::Image get(std::string_view name, const EffectImages3DClient::Shape& shape) const {
        const HaylenGraphics3DEffectImages3DShape shapeValue = EffectImages3DClient::Shape::toC(shape);
        HaylenGraphics3DEffectImages3DImage result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->get(self, haylen::core::ContractValues::toC(name), &shapeValue, &result, failure.getError());
        failure.check(code, kName, "get");
        return EffectImages3DClient::Image::fromC(result);
    }

    [[nodiscard]] EffectImages3DClient::Turns getTurns(std::string_view name, const EffectImages3DClient::Shape& shape) const {
        const HaylenGraphics3DEffectImages3DShape shapeValue = EffectImages3DClient::Shape::toC(shape);
        HaylenGraphics3DEffectImages3DTurns result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTurns(self, haylen::core::ContractValues::toC(name), &shapeValue, &result, failure.getError());
        failure.check(code, kName, "getTurns");
        return EffectImages3DClient::Turns::fromC(result);
    }

    [[nodiscard]] EffectImages3DClient::Image getLast(std::string_view name, const EffectImages3DClient::Shape& shape) const {
        const HaylenGraphics3DEffectImages3DShape shapeValue = EffectImages3DClient::Shape::toC(shape);
        HaylenGraphics3DEffectImages3DImage result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLast(self, haylen::core::ContractValues::toC(name), &shapeValue, &result, failure.getError());
        failure.check(code, kName, "getLast");
        return EffectImages3DClient::Image::fromC(result);
    }

  private:
    const HaylenGraphics3DEffectImages3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
