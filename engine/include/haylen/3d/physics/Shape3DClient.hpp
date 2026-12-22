// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `775811d4caebc1923529c1149e0f148eb2ab03877a96f9c0514c3d6c5ce48604`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.Shape3D`, which calls the table of its provider. A collision shape that a backend made for the bodies of its worlds, which many bodies share and which belongs to no world.
class Shape3DClient final {
  public:
    // What a shape weighs and where it lies, at the density it was made with.
    struct Facts {
        haylen::math::Box3D bounds{};
        haylen::math::Vec3 centerOfMass{};
        float volume{};
        float mass{};
        bool solid{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DShape3DFacts toC(const Facts& value) noexcept {
            HaylenPhysics3DShape3DFacts result{};
            result.header.type = HAYLEN_PHYSICS3D_SHAPE3D_FACTS_TYPE;
            result.header.next = value.next;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.centerOfMass = haylen::core::ContractValues::toC(value.centerOfMass);
            result.volume = value.volume;
            result.mass = value.mass;
            result.solid = value.solid;
            return result;
        }
        [[nodiscard]] static Facts fromC(const HaylenPhysics3DShape3DFacts& value) noexcept {
            Facts result;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.centerOfMass = haylen::core::ContractValues::fromC(value.centerOfMass);
            result.volume = value.volume;
            result.mass = value.mass;
            result.solid = value.solid;
            result.next = value.header.next;
            return result;
        }
    };

    // A corner of a triangle.
    struct Corner {
        haylen::math::Vec3 point{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DShape3DCorner toC(const Corner& value) noexcept {
            HaylenPhysics3DShape3DCorner result{};
            result.header.type = HAYLEN_PHYSICS3D_SHAPE3D_CORNER_TYPE;
            result.header.next = value.next;
            result.point = haylen::core::ContractValues::toC(value.point);
            return result;
        }
        [[nodiscard]] static Corner fromC(const HaylenPhysics3DShape3DCorner& value) noexcept {
            Corner result;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Shape3D";

    Shape3DClient() = default;
    explicit Shape3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DShape3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Shape3DClient::Facts getFacts() const noexcept {
        HaylenPhysics3DShape3DFacts result{};
        table->getFacts(self, &result);
        return Shape3DClient::Facts::fromC(result);
    }

    void readTriangles(HaylenSink corners) const noexcept {
        table->readTriangles(self, corners);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPhysics3DShape3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
