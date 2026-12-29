// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `445bf9bece9fd4819cac8b5160c684e5f6a0faafca1964efb2f6d8304615b0e6`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The client of the service `haylen.graphics2d.PolygonShapes2D`, which calls the table of its provider. The rounded polygons of plugins and the morphs between them, each kept with its triangles until it is released or its owner ends. The shapes and boxes of `DrawLists2D` take one as their form by its handle, and a morph shows its progress as its list draws, so a plugin that moves it records nothing again.
class PolygonShapes2DClient final {
  public:
    // What a polygon is.
    enum class Kind : std::uint32_t {
        Regular,
        Star,
        Circle,
        Rectangle,
        Pill,
        Custom,
    };

    // A corner of a custom polygon.
    struct Vertex {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_VERTEX_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.PolygonShapes2D.Vertex";

        haylen::math::Vec2 position{};
        bool hasRounding{};
        float rounding{};
        bool hasSmoothing{};
        float smoothing{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DPolygonShapes2DVertex toC(const Vertex& value) noexcept {
            HaylenGraphics2DPolygonShapes2DVertex result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.hasRounding = value.hasRounding;
            result.rounding = value.rounding;
            result.hasSmoothing = value.hasSmoothing;
            result.smoothing = value.smoothing;
            return result;
        }
        [[nodiscard]] static Vertex fromC(const HaylenGraphics2DPolygonShapes2DVertex& value) noexcept {
            Vertex result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.hasRounding = value.hasRounding;
            result.rounding = value.rounding;
            result.hasSmoothing = value.hasSmoothing;
            result.smoothing = value.smoothing;
            result.next = value.header.next;
            return result;
        }
    };

    // A polygon whose corners round into arcs, without a size of its own.
    struct Polygon {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_POLYGON_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.PolygonShapes2D.Polygon";

        PolygonShapes2DClient::Kind kind{};
        std::uint32_t points{};
        float innerRadius{};
        float rounding{};
        bool hasInnerRounding{};
        float innerRounding{};
        float smoothing{};
        float rotation{};
        std::span<const HaylenGraphics2DPolygonShapes2DVertex> vertices{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DPolygonShapes2DPolygon toC(const Polygon& value) noexcept {
            HaylenGraphics2DPolygonShapes2DPolygon result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.points = value.points;
            result.innerRadius = value.innerRadius;
            result.rounding = value.rounding;
            result.hasInnerRounding = value.hasInnerRounding;
            result.innerRounding = value.innerRounding;
            result.smoothing = value.smoothing;
            result.rotation = value.rotation;
            result.vertices = value.vertices.data();
            result.verticesCount = value.vertices.size();
            return result;
        }
        [[nodiscard]] static Polygon fromC(const HaylenGraphics2DPolygonShapes2DPolygon& value) noexcept {
            Polygon result;
            result.kind = static_cast<PolygonShapes2DClient::Kind>(value.kind);
            result.points = value.points;
            result.innerRadius = value.innerRadius;
            result.rounding = value.rounding;
            result.hasInnerRounding = value.hasInnerRounding;
            result.innerRounding = value.innerRounding;
            result.smoothing = value.smoothing;
            result.rotation = value.rotation;
            result.vertices = value.verticesCount == 0 ? std::span<const HaylenGraphics2DPolygonShapes2DVertex>() : std::span<const HaylenGraphics2DPolygonShapes2DVertex>(value.vertices, value.verticesCount);
            result.next = value.header.next;
            return result;
        }
    };

    // How a morph is made.
    struct Morph {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_MORPH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.PolygonShapes2D.Morph";

        float progress{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DPolygonShapes2DMorph toC(const Morph& value) noexcept {
            HaylenGraphics2DPolygonShapes2DMorph result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.progress = value.progress;
            return result;
        }
        [[nodiscard]] static Morph fromC(const HaylenGraphics2DPolygonShapes2DMorph& value) noexcept {
            Morph result;
            result.progress = value.progress;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics2d.PolygonShapes2D";

    PolygonShapes2DClient() = default;
    explicit PolygonShapes2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics2DPolygonShapes2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const PolygonShapes2DClient::Polygon& options) const {
        const HaylenGraphics2DPolygonShapes2DPolygon optionsValue = PolygonShapes2DClient::Polygon::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle createMorph(HaylenOwner owner, HaylenHandle start, HaylenHandle finish, const PolygonShapes2DClient::Morph& options) const {
        const HaylenGraphics2DPolygonShapes2DMorph optionsValue = PolygonShapes2DClient::Morph::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createMorph(self, owner, start, finish, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createMorph");
        return result;
    }

    void release(HaylenHandle shape) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, shape, failure.getError());
        failure.check(code, kName, "release");
    }

    void setProgress(HaylenHandle shape, float progress) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setProgress(self, shape, progress, failure.getError());
        failure.check(code, kName, "setProgress");
    }

    [[nodiscard]] bool contains(HaylenHandle shape, haylen::math::Rect2D area, haylen::math::Vec2 point) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->contains(self, shape, haylen::core::ContractValues::toC(area), haylen::core::ContractValues::toC(point), &result, failure.getError());
        failure.check(code, kName, "contains");
        return result;
    }

  private:
    const HaylenGraphics2DPolygonShapes2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::PolygonShapes2DClient::Kind> : EnumTable<haylen::graphics2d::PolygonShapes2DClient::Kind> {
    static constexpr std::array<Entry, 6> kNames{{{"regular", Value::Regular}, {"star", Value::Star}, {"circle", Value::Circle}, {"rectangle", Value::Rectangle}, {"pill", Value::Pill}, {"custom", Value::Custom}}};
};

} // namespace haylen::core
