// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `16c16fd6f93d227a702dc345c6dcfc795859efa179e9106ed2eeaefd717210f9`.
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

// The client of the service `haylen.graphics2d.Paths2D`, which calls the table of its provider. The paths of plugins, shapes of outlines made of lines, curves and arcs, which may cross themselves, overlap each other and cut holes. Each one is kept with its triangles until it is released or its owner ends, so `DrawLists2D` fills and strokes it in many lists and frames and builds triangles only for a path, a size of a pixel or a look that changed.
class Paths2DClient final {
  public:
    // A command of a path. A line or a curve goes on from the end of the command before it, and after a close from the start of the outline that closed, as a new outline.
    enum class Verb : std::uint32_t {
        Move,
        Line,
        Quadratic,
        Cubic,
        Arc,
        Close,
    };

    // A part of the circle around a center.
    struct Arc {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_PATHS2D_ARC_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Paths2D.Arc";

        haylen::math::Vec2 center{};
        float radius{};
        float startAngle{};
        float sweep{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DPaths2DArc toC(const Arc& value) noexcept {
            HaylenGraphics2DPaths2DArc result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.center = haylen::core::ContractValues::toC(value.center);
            result.radius = value.radius;
            result.startAngle = value.startAngle;
            result.sweep = value.sweep;
            return result;
        }
        [[nodiscard]] static Arc fromC(const HaylenGraphics2DPaths2DArc& value) noexcept {
            Arc result;
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.radius = value.radius;
            result.startAngle = value.startAngle;
            result.sweep = value.sweep;
            result.next = value.header.next;
            return result;
        }
    };

    // The outlines of a path.
    struct Commands {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_PATHS2D_COMMANDS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Paths2D.Commands";

        std::span<const uint32_t> verbs{};
        std::span<const HaylenVec2> points{};
        std::span<const HaylenGraphics2DPaths2DArc> arcs{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DPaths2DCommands toC(const Commands& value) noexcept {
            HaylenGraphics2DPaths2DCommands result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.verbs = value.verbs.data();
            result.verbsCount = value.verbs.size();
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.arcs = value.arcs.data();
            result.arcsCount = value.arcs.size();
            return result;
        }
        [[nodiscard]] static Commands fromC(const HaylenGraphics2DPaths2DCommands& value) noexcept {
            Commands result;
            result.verbs = value.verbsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.verbs, value.verbsCount);
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.arcs = value.arcsCount == 0 ? std::span<const HaylenGraphics2DPaths2DArc>() : std::span<const HaylenGraphics2DPaths2DArc>(value.arcs, value.arcsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // An outline of a path as lines.
    struct Outline {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_PATHS2D_OUTLINE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Paths2D.Outline";

        std::span<const HaylenVec2> points{};
        bool closed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DPaths2DOutline toC(const Outline& value) noexcept {
            HaylenGraphics2DPaths2DOutline result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.closed = value.closed;
            return result;
        }
        [[nodiscard]] static Outline fromC(const HaylenGraphics2DPaths2DOutline& value) noexcept {
            Outline result;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.closed = value.closed;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics2d.Paths2D";

    Paths2DClient() = default;
    explicit Paths2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics2DPaths2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Paths2DClient::Commands& options) const {
        const HaylenGraphics2DPaths2DCommands optionsValue = Paths2DClient::Commands::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle path) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, path, failure.getError());
        failure.check(code, kName, "release");
    }

    void setCommands(HaylenHandle path, const Paths2DClient::Commands& commands) const {
        const HaylenGraphics2DPaths2DCommands commandsValue = Paths2DClient::Commands::toC(commands);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setCommands(self, path, &commandsValue, failure.getError());
        failure.check(code, kName, "setCommands");
    }

    void trace(HaylenHandle path, HaylenHandle shape, haylen::math::Rect2D area) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->trace(self, path, shape, haylen::core::ContractValues::toC(area), failure.getError());
        failure.check(code, kName, "trace");
    }

    [[nodiscard]] haylen::math::Rect2D getBounds(HaylenHandle path) const {
        HaylenRect result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBounds(self, path, &result, failure.getError());
        failure.check(code, kName, "getBounds");
        return haylen::core::ContractValues::fromC(result);
    }

    void readOutlines(HaylenHandle path, float tolerance, HaylenSink outlines) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readOutlines(self, path, tolerance, outlines, failure.getError());
        failure.check(code, kName, "readOutlines");
    }

  private:
    const HaylenGraphics2DPaths2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Paths2DClient::Verb> : EnumTable<haylen::graphics2d::Paths2DClient::Verb> {
    static constexpr std::array<Entry, 6> kNames{{{"move", Value::Move}, {"line", Value::Line}, {"quadratic", Value::Quadratic}, {"cubic", Value::Cubic}, {"arc", Value::Arc}, {"close", Value::Close}}};
};

} // namespace haylen::core
