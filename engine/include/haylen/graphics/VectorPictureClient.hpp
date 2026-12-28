// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `0ccd2ab4dcabd6e120ef027ca903987cee1aa6076e675ec7245075b86696b2ab`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

// The client of the interface `haylen.graphics.VectorPicture`, which calls the table of its provider. The picture of one file, which never changes once it is open. The threads of the workers call every function, several at once.
class VectorPictureClient final {
  public:
    // One outline or hole of what a color shows. The outlines of one color form one area.
    struct Outline {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_VECTOR_PICTURE_OUTLINE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.VectorPicture.Outline";

        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        std::span<const HaylenVec2> points{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsVectorPictureOutline toC(const Outline& value) noexcept {
            HaylenGraphicsVectorPictureOutline result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            return result;
        }
        [[nodiscard]] static Outline fromC(const HaylenGraphicsVectorPictureOutline& value) noexcept {
            Outline result;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.VectorPicture";

    VectorPictureClient() = default;
    explicit VectorPictureClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsVectorPictureTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getSize == nullptr) {
            return "the function \"getSize\"";
        }
        if (table->rasterize == nullptr) {
            return "the function \"rasterize\"";
        }
        if (table->listAreas == nullptr) {
            return "the function \"listAreas\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec2 getSize() const noexcept {
        return haylen::core::ContractValues::fromC(table->getSize(self));
    }

    void rasterize(float scale, std::int32_t width, std::int32_t height, varn_dataview* target) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->rasterize(self, scale, width, height, target, failure.getError());
        failure.check(code, kName, "rasterize");
    }

    void listAreas(float tolerance, HaylenSink outlines) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listAreas(self, tolerance, outlines, failure.getError());
        failure.check(code, kName, "listAreas");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenGraphicsVectorPictureTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
