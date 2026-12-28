// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `eb9d4b1edb496d734ea263bc20580b12b82aee288bf5e48f5587f45e5d64d2d4`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTerrain3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// The client of the service `haylen.terrain3d.Terrains3D`, which calls the table of its provider. The terrains of plugins, each kept until it is released or its owner ends. The `terrain3d` component of a node draws a terrain and collides with it, and shows every change of its samples from the next frame. An asset type with the value `Terrain3D` hands one out as the asset `terrain3d` of a file of its own format.
class Terrains3DClient final {
  public:
    // What a brush does.
    enum class BrushKind : std::uint32_t {
        Raise,
        Lower,
        Smooth,
        Flatten,
        Paint,
        Density,
        Hole,
        Fill,
    };

    // How `create` makes a terrain. A struct of zeros is the terrain of `terrain3d.newTerrain` without options.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TERRAINS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Terrains3D.Options";

        std::uint32_t resolution{};
        float size{};
        float height{};
        haylen::math::Vec3 position{};
        std::uint32_t chunkCells{};
        std::uint32_t layers{};
        std::uint32_t densityMaps{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTerrains3DOptions toC(const Options& value) noexcept {
            HaylenTerrain3DTerrains3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.resolution = value.resolution;
            result.size = value.size;
            result.height = value.height;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.chunkCells = value.chunkCells;
            result.layers = value.layers;
            result.densityMaps = value.densityMaps;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenTerrain3DTerrains3DOptions& value) noexcept {
            Options result;
            result.resolution = value.resolution;
            result.size = value.size;
            result.height = value.height;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.chunkCells = value.chunkCells;
            result.layers = value.layers;
            result.densityMaps = value.densityMaps;
            result.next = value.header.next;
            return result;
        }
    };

    // What a terrain is now.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TERRAINS3D_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Terrains3D.Description";

        Terrains3DClient::Options options{};
        float spacing{};
        haylen::math::Box3D bounds{};
        std::uint32_t holes{};
        std::uint32_t revision{};
        std::uint32_t shapeRevision{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTerrains3DDescription toC(const Description& value) noexcept {
            HaylenTerrain3DTerrains3DDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.options = Terrains3DClient::Options::toC(value.options);
            result.spacing = value.spacing;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.holes = value.holes;
            result.revision = value.revision;
            result.shapeRevision = value.shapeRevision;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenTerrain3DTerrains3DDescription& value) noexcept {
            Description result;
            result.options = Terrains3DClient::Options::fromC(value.options);
            result.spacing = value.spacing;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.holes = value.holes;
            result.revision = value.revision;
            result.shapeRevision = value.shapeRevision;
            result.next = value.header.next;
            return result;
        }
    };

    // A block of samples.
    struct Region {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TERRAINS3D_REGION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Terrains3D.Region";

        std::uint32_t column{};
        std::uint32_t row{};
        std::uint32_t columns{};
        std::uint32_t rows{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTerrains3DRegion toC(const Region& value) noexcept {
            HaylenTerrain3DTerrains3DRegion result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.column = value.column;
            result.row = value.row;
            result.columns = value.columns;
            result.rows = value.rows;
            return result;
        }
        [[nodiscard]] static Region fromC(const HaylenTerrain3DTerrains3DRegion& value) noexcept {
            Region result;
            result.column = value.column;
            result.row = value.row;
            result.columns = value.columns;
            result.rows = value.rows;
            result.next = value.header.next;
            return result;
        }
    };

    // The samples of a region, row by row from the smallest z, each kind in a view of its own, or null to leave that kind out.
    struct Samples {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TERRAINS3D_SAMPLES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Terrains3D.Samples";

        varn_dataview* heights = nullptr;
        varn_dataview* holes = nullptr;
        varn_dataview* weights = nullptr;
        varn_dataview* density = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTerrains3DSamples toC(const Samples& value) noexcept {
            HaylenTerrain3DTerrains3DSamples result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.heights = value.heights;
            result.holes = value.holes;
            result.weights = value.weights;
            result.density = value.density;
            return result;
        }
        [[nodiscard]] static Samples fromC(const HaylenTerrain3DTerrains3DSamples& value) noexcept {
            Samples result;
            result.heights = value.heights;
            result.holes = value.holes;
            result.weights = value.weights;
            result.density = value.density;
            result.next = value.header.next;
            return result;
        }
    };

    // A brush over a circle.
    struct Brush {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TERRAINS3D_BRUSH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Terrains3D.Brush";

        Terrains3DClient::BrushKind kind{};
        haylen::math::Vec2 center{};
        float radius{};
        float strength{};
        float falloff{};
        float target{};
        std::uint32_t layer{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTerrains3DBrush toC(const Brush& value) noexcept {
            HaylenTerrain3DTerrains3DBrush result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.center = haylen::core::ContractValues::toC(value.center);
            result.radius = value.radius;
            result.strength = value.strength;
            result.falloff = value.falloff;
            result.target = value.target;
            result.layer = value.layer;
            return result;
        }
        [[nodiscard]] static Brush fromC(const HaylenTerrain3DTerrains3DBrush& value) noexcept {
            Brush result;
            result.kind = static_cast<Terrains3DClient::BrushKind>(value.kind);
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.radius = value.radius;
            result.strength = value.strength;
            result.falloff = value.falloff;
            result.target = value.target;
            result.layer = value.layer;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a ray meets a terrain.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TERRAINS3D_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Terrains3D.Hit";

        bool hit{};
        haylen::math::Vec3 point{};
        haylen::math::Vec3 normal{};
        float distance{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTerrains3DHit toC(const Hit& value) noexcept {
            HaylenTerrain3DTerrains3DHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hit = value.hit;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.distance = value.distance;
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenTerrain3DTerrains3DHit& value) noexcept {
            Hit result;
            result.hit = value.hit;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.distance = value.distance;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.terrain3d.Terrains3D";

    Terrains3DClient() = default;
    explicit Terrains3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenTerrain3DTerrains3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Terrains3DClient::Options& options) const {
        const HaylenTerrain3DTerrains3DOptions optionsValue = Terrains3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] Terrains3DClient::Description describe(HaylenHandle terrain) const {
        HaylenTerrain3DTerrains3DDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, terrain, &result, failure.getError());
        failure.check(code, kName, "describe");
        return Terrains3DClient::Description::fromC(result);
    }

    void setPosition(HaylenHandle terrain, haylen::math::Vec3 position) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPosition(self, terrain, haylen::core::ContractValues::toC(position), failure.getError());
        failure.check(code, kName, "setPosition");
    }

    void setOfComponent(HaylenHandle terrain, std::uint64_t tree, std::uint64_t node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOfComponent(self, terrain, tree, node, failure.getError());
        failure.check(code, kName, "setOfComponent");
    }

    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOfComponent(self, tree, node, owner, &result, failure.getError());
        failure.check(code, kName, "getOfComponent");
        return result;
    }

    void setMaterialOfComponent(HaylenHandle material, std::uint64_t tree, std::uint64_t node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMaterialOfComponent(self, material, tree, node, failure.getError());
        failure.check(code, kName, "setMaterialOfComponent");
    }

    void readRegion(HaylenHandle terrain, const Terrains3DClient::Region& region, const Terrains3DClient::Samples& samples) const {
        const HaylenTerrain3DTerrains3DRegion regionValue = Terrains3DClient::Region::toC(region);
        const HaylenTerrain3DTerrains3DSamples samplesValue = Terrains3DClient::Samples::toC(samples);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readRegion(self, terrain, &regionValue, &samplesValue, failure.getError());
        failure.check(code, kName, "readRegion");
    }

    void writeRegion(HaylenHandle terrain, const Terrains3DClient::Region& region, const Terrains3DClient::Samples& samples, const Terrains3DClient::Samples& before) const {
        const HaylenTerrain3DTerrains3DRegion regionValue = Terrains3DClient::Region::toC(region);
        const HaylenTerrain3DTerrains3DSamples samplesValue = Terrains3DClient::Samples::toC(samples);
        const HaylenTerrain3DTerrains3DSamples beforeValue = Terrains3DClient::Samples::toC(before);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->writeRegion(self, terrain, &regionValue, &samplesValue, &beforeValue, failure.getError());
        failure.check(code, kName, "writeRegion");
    }

    [[nodiscard]] Terrains3DClient::Region findBrushed(HaylenHandle terrain, const Terrains3DClient::Brush& brush) const {
        const HaylenTerrain3DTerrains3DBrush brushValue = Terrains3DClient::Brush::toC(brush);
        HaylenTerrain3DTerrains3DRegion result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findBrushed(self, terrain, &brushValue, &result, failure.getError());
        failure.check(code, kName, "findBrushed");
        return Terrains3DClient::Region::fromC(result);
    }

    void applyBrush(HaylenHandle terrain, const Terrains3DClient::Brush& brush) const {
        const HaylenTerrain3DTerrains3DBrush brushValue = Terrains3DClient::Brush::toC(brush);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->applyBrush(self, terrain, &brushValue, failure.getError());
        failure.check(code, kName, "applyBrush");
    }

    [[nodiscard]] float getHeight(HaylenHandle terrain, float x, float z) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getHeight(self, terrain, x, z, &result, failure.getError());
        failure.check(code, kName, "getHeight");
        return result;
    }

    [[nodiscard]] haylen::math::Vec3 getNormal(HaylenHandle terrain, float x, float z) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNormal(self, terrain, x, z, &result, failure.getError());
        failure.check(code, kName, "getNormal");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] Terrains3DClient::Hit raycast(HaylenHandle terrain, haylen::math::Vec3 origin, haylen::math::Vec3 direction, float maxDistance) const {
        HaylenTerrain3DTerrains3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycast(self, terrain, haylen::core::ContractValues::toC(origin), haylen::core::ContractValues::toC(direction), maxDistance, &result, failure.getError());
        failure.check(code, kName, "raycast");
        return Terrains3DClient::Hit::fromC(result);
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle terrain) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, terrain, &result, failure.getError());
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

    void release(HaylenHandle terrain) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, terrain, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenTerrain3DTerrains3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::terrain3d

namespace haylen::core {

template <> struct EnumNames<haylen::terrain3d::Terrains3DClient::BrushKind> : EnumTable<haylen::terrain3d::Terrains3DClient::BrushKind> {
    static constexpr std::array<Entry, 8> kNames{{{"raise", Value::Raise}, {"lower", Value::Lower}, {"smooth", Value::Smooth}, {"flatten", Value::Flatten}, {"paint", Value::Paint}, {"density", Value::Density}, {"hole", Value::Hole}, {"fill", Value::Fill}}};
};

} // namespace haylen::core
