// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `eb8ee31fef8befe15d7e751d9f4f67a2b606b2d412af0e2fe7af97aefcde0bed`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenProcedural3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

// The client of the interface `haylen.procedural3d.Boolean3D`, which calls the table of its provider. Joins, cuts and intersects closed meshes. The engine checks both solids before it calls the boolean and gives the result its materials, normals and texture coordinates afterwards, from the triangle that each face of it comes from.
class Boolean3DClient final {
  public:
    // What a boolean keeps of two solids.
    enum class Operation : std::uint32_t {
        Union,
        Subtract,
        Intersect,
    };

    // A closed mesh that the engine checked: every edge joins as many triangles in one direction as in the other, no triangle names a point twice, no two points share a position and the triangles face out of a space with a volume.
    struct Solid {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_BOOLEAN3D_SOLID_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Boolean3D.Solid";

        std::span<const HaylenVec3> points{};
        std::span<const uint32_t> corners{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DBoolean3DSolid toC(const Solid& value) noexcept {
            HaylenProcedural3DBoolean3DSolid result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.corners = value.corners.data();
            result.cornersCount = value.corners.size();
            return result;
        }
        [[nodiscard]] static Solid fromC(const HaylenProcedural3DBoolean3DSolid& value) noexcept {
            Solid result;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(value.points, value.pointsCount);
            result.corners = value.cornersCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.corners, value.cornersCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A point of the result.
    struct Point {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_BOOLEAN3D_POINT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Boolean3D.Point";

        haylen::math::Vec3 position{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DBoolean3DPoint toC(const Point& value) noexcept {
            HaylenProcedural3DBoolean3DPoint result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            return result;
        }
        [[nodiscard]] static Point fromC(const HaylenProcedural3DBoolean3DPoint& value) noexcept {
            Point result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.next = value.header.next;
            return result;
        }
    };

    // A triangle of the result, whose corners run counter-clockwise seen from outside.
    struct Face {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_BOOLEAN3D_FACE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Boolean3D.Face";

        std::uint32_t a{};
        std::uint32_t b{};
        std::uint32_t c{};
        std::uint32_t source{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DBoolean3DFace toC(const Face& value) noexcept {
            HaylenProcedural3DBoolean3DFace result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.a = value.a;
            result.b = value.b;
            result.c = value.c;
            result.source = value.source;
            return result;
        }
        [[nodiscard]] static Face fromC(const HaylenProcedural3DBoolean3DFace& value) noexcept {
            Face result;
            result.a = value.a;
            result.b = value.b;
            result.c = value.c;
            result.source = value.source;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.procedural3d.Boolean3D";

    Boolean3DClient() = default;
    explicit Boolean3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenProcedural3DBoolean3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->combine == nullptr) {
            return "the function \"combine\"";
        }
        return {};
    }

    void combine(const Boolean3DClient::Solid& first, const Boolean3DClient::Solid& second, Boolean3DClient::Operation operation, HaylenSink points, HaylenSink faces) const {
        const HaylenProcedural3DBoolean3DSolid firstValue = Boolean3DClient::Solid::toC(first);
        const HaylenProcedural3DBoolean3DSolid secondValue = Boolean3DClient::Solid::toC(second);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->combine(self, &firstValue, &secondValue, static_cast<std::uint32_t>(operation), points, faces, failure.getError());
        failure.check(code, kName, "combine");
    }

  private:
    const HaylenProcedural3DBoolean3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::Boolean3DClient::Operation> : EnumTable<haylen::procedural3d::Boolean3DClient::Operation> {
    static constexpr std::array<Entry, 3> kNames{{{"union", Value::Union}, {"subtract", Value::Subtract}, {"intersect", Value::Intersect}}};
};

} // namespace haylen::core
