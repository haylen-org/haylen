// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `34b8003257f4f085211da62b7c0535b88ba466b87827986c4e8eb20eb241d79c`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

// The client of the interface `haylen.graphics.OutputTap`, which calls the table of its provider. A plugin that hears the image of every output of the app in every frame, such as an encoder of video that streams what a car display or a second screen shows. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
class OutputTapClient final {
  public:
    // The image of an output that the frame drew.
    struct Image {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_OUTPUT_TAP_IMAGE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.OutputTap.Image";

        std::int32_t surface{};
        std::uint64_t image{};
        haylen::math::Vec2 size{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsOutputTapImage toC(const Image& value) noexcept {
            HaylenGraphicsOutputTapImage result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.surface = value.surface;
            result.image = value.image;
            result.size = haylen::core::ContractValues::toC(value.size);
            return result;
        }
        [[nodiscard]] static Image fromC(const HaylenGraphicsOutputTapImage& value) noexcept {
            Image result;
            result.surface = value.surface;
            result.image = value.image;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.OutputTap";

    OutputTapClient() = default;
    explicit OutputTapClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsOutputTapTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->tap == nullptr) {
            return "the function \"tap\"";
        }
        return {};
    }

    void tap(const OutputTapClient::Image& image) const {
        const HaylenGraphicsOutputTapImage imageValue = OutputTapClient::Image::toC(image);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->tap(self, &imageValue, failure.getError());
        failure.check(code, kName, "tap");
    }

  private:
    const HaylenGraphicsOutputTapTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
