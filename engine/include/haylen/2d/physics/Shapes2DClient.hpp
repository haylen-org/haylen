// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `6c3f426ce49f36229920afb714833b5b209e2ae18ef6691e2c431bc7e8f620b7`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Shapes2D`, which calls the table of its provider. The collision shapes of 2D physics as handles. Plugins make them for the shape casts and overlaps of `Worlds2D`, and a backend of a plugin reads the geometry of the shapes of bodies and queries. A shape never changes. The handle of a shape that a plugin made stays valid until `release`, and one that the engine hands a backend while a body or a query holds the shape.
class Shapes2DClient final {
  public:
    // The kind of a shape.
    enum class ShapeKind : std::uint32_t {
        Circle,
        Box,
        Capsule,
        Segment,
        Polygon,
        Chain,
        Compound,
    };

    // Whether the parts of a child of a compound are sensors.
    enum class ChildSensor : std::uint32_t {
        Inherit,
        Solid,
        Sensor,
    };

    // The geometry of a shape, of which its kind reads the fields that it has.
    struct Shape {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_SHAPES2D_SHAPE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Shapes2D.Shape";

        Shapes2DClient::ShapeKind kind{};
        float radius{};
        haylen::math::Vec2 size{};
        haylen::math::Vec2 first{};
        haylen::math::Vec2 second{};
        bool loop{};
        bool ghosts{};
        haylen::math::Vec2 before{};
        haylen::math::Vec2 after{};
        std::uint32_t points{};
        std::uint32_t pieces{};
        std::uint32_t children{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DShapes2DShape toC(const Shape& value) noexcept {
            HaylenPhysics2DShapes2DShape result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.first = haylen::core::ContractValues::toC(value.first);
            result.second = haylen::core::ContractValues::toC(value.second);
            result.loop = value.loop;
            result.ghosts = value.ghosts;
            result.before = haylen::core::ContractValues::toC(value.before);
            result.after = haylen::core::ContractValues::toC(value.after);
            result.points = value.points;
            result.pieces = value.pieces;
            result.children = value.children;
            return result;
        }
        [[nodiscard]] static Shape fromC(const HaylenPhysics2DShapes2DShape& value) noexcept {
            Shape result;
            result.kind = static_cast<Shapes2DClient::ShapeKind>(value.kind);
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.first = haylen::core::ContractValues::fromC(value.first);
            result.second = haylen::core::ContractValues::fromC(value.second);
            result.loop = value.loop;
            result.ghosts = value.ghosts;
            result.before = haylen::core::ContractValues::fromC(value.before);
            result.after = haylen::core::ContractValues::fromC(value.after);
            result.points = value.points;
            result.pieces = value.pieces;
            result.children = value.children;
            result.next = value.header.next;
            return result;
        }
    };

    // One point of a shape.
    struct Point {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_SHAPES2D_POINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Shapes2D.Point";

        haylen::math::Vec2 value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DShapes2DPoint toC(const Point& value) noexcept {
            HaylenPhysics2DShapes2DPoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.value = haylen::core::ContractValues::toC(value.value);
            return result;
        }
        [[nodiscard]] static Point fromC(const HaylenPhysics2DShapes2DPoint& value) noexcept {
            Point result;
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.next = value.header.next;
            return result;
        }
    };

    // A child of a compound.
    struct Child {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_SHAPES2D_CHILD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Shapes2D.Child";

        HaylenHandle shape{};
        haylen::math::Vec2 position{};
        float rotation{};
        Simulation2DClient::Material material{};
        bool ownMaterial{};
        Simulation2DClient::Filter filter{};
        bool ownFilter{};
        Shapes2DClient::ChildSensor sensor{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DShapes2DChild toC(const Child& value) noexcept {
            HaylenPhysics2DShapes2DChild result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.material = Simulation2DClient::Material::toC(value.material);
            result.ownMaterial = value.ownMaterial;
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            result.ownFilter = value.ownFilter;
            result.sensor = static_cast<std::uint32_t>(value.sensor);
            return result;
        }
        [[nodiscard]] static Child fromC(const HaylenPhysics2DShapes2DChild& value) noexcept {
            Child result;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.material = Simulation2DClient::Material::fromC(value.material);
            result.ownMaterial = value.ownMaterial;
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.ownFilter = value.ownFilter;
            result.sensor = static_cast<Shapes2DClient::ChildSensor>(value.sensor);
            result.next = value.header.next;
            return result;
        }
    };

    // A new shape, of which its kind reads the fields that it has.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_SHAPES2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Shapes2D.Options";

        Shapes2DClient::ShapeKind kind{};
        float radius{};
        haylen::math::Vec2 size{};
        haylen::math::Vec2 first{};
        haylen::math::Vec2 second{};
        std::span<const HaylenVec2> points{};
        bool loop{};
        bool ghosts{};
        haylen::math::Vec2 before{};
        haylen::math::Vec2 after{};
        std::span<const HaylenPhysics2DShapes2DChild> children{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DShapes2DOptions toC(const Options& value) noexcept {
            HaylenPhysics2DShapes2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.first = haylen::core::ContractValues::toC(value.first);
            result.second = haylen::core::ContractValues::toC(value.second);
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.loop = value.loop;
            result.ghosts = value.ghosts;
            result.before = haylen::core::ContractValues::toC(value.before);
            result.after = haylen::core::ContractValues::toC(value.after);
            result.children = value.children.data();
            result.childrenCount = value.children.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics2DShapes2DOptions& value) noexcept {
            Options result;
            result.kind = static_cast<Shapes2DClient::ShapeKind>(value.kind);
            result.radius = value.radius;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.first = haylen::core::ContractValues::fromC(value.first);
            result.second = haylen::core::ContractValues::fromC(value.second);
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.loop = value.loop;
            result.ghosts = value.ghosts;
            result.before = haylen::core::ContractValues::fromC(value.before);
            result.after = haylen::core::ContractValues::fromC(value.after);
            result.children = value.childrenCount == 0 ? std::span<const HaylenPhysics2DShapes2DChild>() : std::span<const HaylenPhysics2DShapes2DChild>(value.children, value.childrenCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Shapes2D";

    Shapes2DClient() = default;
    explicit Shapes2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DShapes2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Shapes2DClient::Options& options) const {
        const HaylenPhysics2DShapes2DOptions optionsValue = Shapes2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle shape) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, shape, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] Shapes2DClient::Shape getShape(HaylenHandle shape) const {
        HaylenPhysics2DShapes2DShape result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getShape(self, shape, &result, failure.getError());
        failure.check(code, kName, "getShape");
        return Shapes2DClient::Shape::fromC(result);
    }

    void readPoints(HaylenHandle shape, HaylenSink points) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readPoints(self, shape, points, failure.getError());
        failure.check(code, kName, "readPoints");
    }

    void readPiece(HaylenHandle shape, std::uint32_t piece, HaylenSink points) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readPiece(self, shape, piece, points, failure.getError());
        failure.check(code, kName, "readPiece");
    }

    [[nodiscard]] Shapes2DClient::Child getChild(HaylenHandle shape, std::uint32_t index) const {
        HaylenPhysics2DShapes2DChild result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getChild(self, shape, index, &result, failure.getError());
        failure.check(code, kName, "getChild");
        return Shapes2DClient::Child::fromC(result);
    }

  private:
    const HaylenPhysics2DShapes2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Shapes2DClient::ShapeKind> : EnumTable<haylen::physics2d::Shapes2DClient::ShapeKind> {
    static constexpr std::array<Entry, 7> kNames{{{"circle", Value::Circle}, {"box", Value::Box}, {"capsule", Value::Capsule}, {"segment", Value::Segment}, {"polygon", Value::Polygon}, {"chain", Value::Chain}, {"compound", Value::Compound}}};
};

template <> struct EnumNames<haylen::physics2d::Shapes2DClient::ChildSensor> : EnumTable<haylen::physics2d::Shapes2DClient::ChildSensor> {
    static constexpr std::array<Entry, 3> kNames{{{"inherit", Value::Inherit}, {"solid", Value::Solid}, {"sensor", Value::Sensor}}};
};

} // namespace haylen::core
