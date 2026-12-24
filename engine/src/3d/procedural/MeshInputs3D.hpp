#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/procedural/BuildingMesher3D.hpp"
#include "haylen/3d/procedural/CityLayout3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/3d/procedural/LSystem3D.hpp"
#include "haylen/3d/procedural/SpaceColonization3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"
#include "haylen/3d/procedural/TreeMesher3D.hpp"
#include "haylen/3d/procedural/TreeSkeleton3D.hpp"
#include "haylen/3d/procedural/VoxelMesher3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

// Copies what a plugin hands the calls of `haylen.procedural3d.Generators3D` that build meshes, cities, trees and solids into values that a job owns, as `GeneratorInputs3D` does for the grids. A value whose generator reads a list of the caller holds the list itself and hands it over in its `build` or `grow`, on the thread of the job.
class MeshInputs3D final {
  public:
    struct Building {
        std::vector<std::vector<math::Vec2>> plan{};
        BuildingMesher3D::Options options{};
    };

    // The ground is only there for a call that asks for it.
    struct City {
        std::vector<math::Vec2> outline{};
        CityLayout3D::Options options{};
        std::uint64_t seed = 0;
        std::optional<CityLayout3D::GroundOptions> ground{};

        [[nodiscard]] CityLayout3D plan() const;
    };

    struct Crown {
        std::vector<math::Vec3> points{};
        SpaceColonization3D::Options options{};
        std::uint64_t seed = 0;

        [[nodiscard]] TreeSkeleton3D grow() const;
    };

    struct BlockBox {
        spatial3d::Cell3D first{};
        spatial3d::Cell3D size{};
        float spacing = 1.0F;
        bool isBordered = false;
        std::vector<VoxelVolume3D::Block> blocks{};
        std::vector<VoxelMesher3D::Kind> kinds{};
        VoxelMesher3D::Options options{};

        [[nodiscard]] Geometry3D build() const;
    };

    struct Field {
        DistanceField3D::Options options{};
        std::vector<float> values{};
        std::vector<math::Color> colors{};

        [[nodiscard]] DistanceField3D build() const;
    };

    MeshInputs3D() = delete;

    [[nodiscard]] static Building toBuilding(const Generators3DClient::BuildingOptions& options);
    [[nodiscard]] static City toCity(const Generators3DClient::CityOptions& options);
    [[nodiscard]] static LSystem3D::Options toPlant(const Generators3DClient::PlantOptions& options);
    [[nodiscard]] static Crown toCrown(const Generators3DClient::CrownOptions& options);
    [[nodiscard]] static TreeSkeleton3D toTree(const Generators3DClient::Tree& tree);
    [[nodiscard]] static TreeMesher3D::Options toLook(const Generators3DClient::TreeMeshOptions& options);
    [[nodiscard]] static BlockBox toBox(const Generators3DClient::Blocks& blocks, const Generators3DClient::BlockMeshOptions& options);
    [[nodiscard]] static Field toField(const Generators3DClient::Field& field);
    [[nodiscard]] static std::vector<DistanceField3D::Edit> toEdits(std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits);
    [[nodiscard]] static SurfaceExtraction3D::Options toSurface(const Generators3DClient::SurfaceOptions& options);

  private:
    [[nodiscard]] static std::vector<math::Vec2> toPoints(std::span<const HaylenVec2> points);
    [[nodiscard]] static std::vector<math::Vec3> toPoints(std::span<const HaylenVec3> points);
    [[nodiscard]] static TreeSkeleton3D::Thickness toThickness(const Generators3DClient::Thickness& thickness) noexcept;
    [[nodiscard]] static DistanceField3D::Shape toShape(const Generators3DClient::FieldShape& shape);
};

} // namespace haylen::procedural3d
