#include "3d/procedural/MeshInputs3D.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <string>

#include "3d/procedural/GeneratorInputs3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

CityLayout3D MeshInputs3D::City::plan() const {
    CityLayout3D::Options chosen = options;
    chosen.outline = outline;
    math::Random random(seed);
    return CityLayout3D::plan(chosen, random);
}

TreeSkeleton3D MeshInputs3D::Crown::grow() const {
    SpaceColonization3D::Options chosen = options;
    chosen.points = points;
    math::Random random(seed);
    return SpaceColonization3D::grow(chosen, random);
}

Geometry3D MeshInputs3D::BlockBox::build() const {
    VoxelMesher3D::Options chosen = options;
    chosen.kinds = kinds;
    return VoxelMesher3D::build(VoxelVolume3D::copySection({.voxelSize = spacing}, {.first = first, .size = size, .blocks = blocks, .isBordered = isBordered}), chosen);
}

DistanceField3D MeshInputs3D::Field::build() const {
    DistanceField3D field(options);
    if (!values.empty()) {
        field.setValues(values);
    }

    field.setColors(colors);
    return field;
}

MeshInputs3D::Building MeshInputs3D::toBuilding(const Generators3DClient::BuildingOptions& options) {
    Building result;
    for (const HaylenProcedural3DGenerators3DOutline& outline : options.plan) {
        result.plan.push_back(toPoints(Generators3DClient::Outline::fromC(outline).points));
    }

    const Generators3DClient::Roof& roof = options.roof;
    result.options.floors = options.floors;
    result.options.floorHeight = options.floorHeight;
    result.options.roof = {
        .shape = core::ContractEnums::convert<BuildingMesher3D::RoofShape>(roof.shape, "shape of a roof"),
        .parapetHeight = roof.parapetHeight,
        .parapetWidth = roof.parapetWidth,
        .pitch = roof.pitch,
        .overhang = roof.overhang,
        .thickness = roof.thickness,
    };
    if (options.groundFloorHeight != 0.0F) {
        result.options.groundFloorHeight = options.groundFloorHeight;
    }

    const Generators3DClient::Windows& windows = options.windows;
    if (windows.size != math::Vec2{}) {
        result.options.windows = BuildingMesher3D::Windows{.size = windows.size, .sill = windows.sill, .spacing = windows.spacing, .margin = windows.margin, .depth = windows.depth, .groundFloor = windows.groundFloor};
    }

    return result;
}

MeshInputs3D::City MeshInputs3D::toCity(const Generators3DClient::CityOptions& options) {
    City result{.outline = toPoints(options.outline), .seed = options.seed};
    result.options.blockArea = options.blockArea;
    result.options.streetWidth = options.streetWidth;
    result.options.avenueWidth = options.avenueWidth;
    result.options.avenues = options.avenues;
    result.options.sidewalk = options.sidewalk;
    result.options.lotArea = options.lotArea;
    result.options.minLotWidth = options.minLotWidth;
    result.options.variation = options.variation;
    result.options.irregularity = options.irregularity;
    if (options.ground) {
        result.ground = CityLayout3D::GroundOptions{.curb = options.curb};
    }

    return result;
}

LSystem3D::Options MeshInputs3D::toPlant(const Generators3DClient::PlantOptions& options) {
    LSystem3D::Options result{
        .axiom = std::string(options.axiom),
        .rounds = options.rounds,
        .angle = options.angle,
        .step = options.step,
        .lengthScale = options.lengthScale,
        .angleVariation = options.angleVariation,
        .stepVariation = options.stepVariation,
        .bend = options.bend,
        .thickness = toThickness(options.thickness),
    };
    for (const HaylenProcedural3DGenerators3DPlantRule& given : options.rules) {
        const Generators3DClient::PlantRule rule = Generators3DClient::PlantRule::fromC(given);
        if (rule.symbol.size() != 1) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The rule for \"{}\" replaces no single symbol. Give each rule one character of ASCII, such as \"F\".", rule.symbol));
        }

        result.rules.push_back({.symbol = rule.symbol.front(), .text = std::string(rule.text), .weight = rule.weight});
    }

    return result;
}

MeshInputs3D::Crown MeshInputs3D::toCrown(const Generators3DClient::CrownOptions& options) {
    Crown result{.points = toPoints(options.points), .seed = options.seed};
    result.options.crown = options.crown;
    result.options.shape = core::ContractEnums::convert<SpaceColonization3D::CrownShape>(options.shape, "shape of a crown");
    result.options.pointCount = options.pointCount;
    result.options.root = options.root;
    result.options.segmentLength = options.segmentLength;
    result.options.influenceDistance = options.influenceDistance;
    result.options.killDistance = options.killDistance;
    result.options.lift = options.lift;
    result.options.thickness = toThickness(options.thickness);
    return result;
}

// The parent -1 of the contract is the node without a parent, and every other negative one names a node past the last, which the mesher refuses.
TreeSkeleton3D MeshInputs3D::toTree(const Generators3DClient::Tree& tree) {
    TreeSkeleton3D result;
    result.nodes.reserve(tree.nodes.size());
    result.leaves.reserve(tree.leaves.size());
    for (const HaylenProcedural3DGenerators3DTreeNode& node : tree.nodes) {
        result.nodes.push_back({.position = core::ContractValues::fromC(node.position), .parent = static_cast<std::uint32_t>(node.parent), .radius = node.radius});
    }

    for (const HaylenProcedural3DGenerators3DTreeLeaf& leaf : tree.leaves) {
        result.leaves.push_back({.node = leaf.node, .direction = core::ContractValues::fromC(leaf.direction)});
    }

    return result;
}

TreeMesher3D::Options MeshInputs3D::toLook(const Generators3DClient::TreeMeshOptions& options) {
    TreeMesher3D::Options result{.sides = options.sides, .minRadius = options.minRadius, .barkLength = options.barkLength};
    const Generators3DClient::Leaves& leaves = options.leaves;
    if (leaves.cards != 0) {
        result.leaves = TreeMesher3D::Leaves{.size = leaves.size, .spacing = leaves.spacing, .maxRadius = leaves.maxRadius, .tilt = leaves.tilt, .variation = leaves.variation, .cards = leaves.cards, .roundness = leaves.roundness};
    }

    return result;
}

MeshInputs3D::BlockBox MeshInputs3D::toBox(const Generators3DClient::Blocks& blocks, const Generators3DClient::BlockMeshOptions& options) {
    const std::uint64_t layer = blocks.width < 1 || blocks.height < 1 ? 0 : static_cast<std::uint64_t>(blocks.width) * static_cast<std::uint64_t>(blocks.height);
    if (layer == 0 || blocks.depth < 1 || blocks.blocks.size() % layer != 0 || blocks.blocks.size() / layer != static_cast<std::uint64_t>(blocks.depth)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A box of {} by {} by {} blocks has {} of them. Give it one block for each place.", blocks.width, blocks.height, blocks.depth, blocks.blocks.size()));
    }

    BlockBox result{
        .first = {options.x, options.y, options.z},
        .size = {blocks.width, blocks.height, blocks.depth},
        .spacing = options.spacing,
        .isBordered = options.bordered,
        .options = {.occlusion = options.occlusion, .isMerged = options.merged},
    };
    result.blocks.reserve(blocks.blocks.size());
    std::ranges::transform(blocks.blocks, std::back_inserter(result.blocks), &GeneratorInputs3D::toBlock);
    for (const HaylenProcedural3DGenerators3DBlockKind& kind : options.kinds) {
        result.kinds.push_back({.top = kind.top, .side = kind.side, .bottom = kind.bottom, .color = core::ContractValues::fromC(kind.color), .isTransparent = kind.transparent});
    }

    return result;
}

MeshInputs3D::Field MeshInputs3D::toField(const Generators3DClient::Field& field) {
    Field result{
        .options = {.width = field.width, .height = field.height, .depth = field.depth, .spacing = field.spacing, .origin = field.origin, .band = field.band},
        .values = {field.values.begin(), field.values.end()},
    };
    result.colors.reserve(field.colors.size());
    std::ranges::transform(field.colors, std::back_inserter(result.colors), [](HaylenColor color) { return core::ContractValues::fromC(color); });
    return result;
}

std::vector<DistanceField3D::Edit> MeshInputs3D::toEdits(std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits) {
    std::vector<DistanceField3D::Edit> result;
    result.reserve(edits.size());
    for (const HaylenProcedural3DGenerators3DFieldEdit& given : edits) {
        const Generators3DClient::FieldEdit edit = Generators3DClient::FieldEdit::fromC(given);
        DistanceField3D::Edit& added = result.emplace_back();
        added.operation = core::ContractEnums::convert<DistanceField3D::Operation>(edit.operation, "operation of an edit");
        added.shape = toShape(edit.shape);
        added.blend = edit.blend;
        if (edit.painted) {
            added.color = edit.color;
        }
    }

    return result;
}

SurfaceExtraction3D::Options MeshInputs3D::toSurface(const Generators3DClient::SurfaceOptions& options) {
    SurfaceExtraction3D::Options result{.method = core::ContractEnums::convert<SurfaceExtraction3D::Method>(options.method, "method of a surface"), .level = options.level};
    if (options.limited) {
        result.region = options.region;
    }

    return result;
}

std::vector<math::Vec2> MeshInputs3D::toPoints(std::span<const HaylenVec2> points) {
    std::vector<math::Vec2> result;
    result.reserve(points.size());
    std::ranges::transform(points, std::back_inserter(result), [](HaylenVec2 point) { return core::ContractValues::fromC(point); });
    return result;
}

std::vector<math::Vec3> MeshInputs3D::toPoints(std::span<const HaylenVec3> points) {
    std::vector<math::Vec3> result;
    result.reserve(points.size());
    std::ranges::transform(points, std::back_inserter(result), [](HaylenVec3 point) { return core::ContractValues::fromC(point); });
    return result;
}

TreeSkeleton3D::Thickness MeshInputs3D::toThickness(const Generators3DClient::Thickness& thickness) noexcept {
    return {.tipRadius = thickness.tipRadius, .exponent = thickness.exponent, .taper = thickness.taper};
}

DistanceField3D::Shape MeshInputs3D::toShape(const Generators3DClient::FieldShape& shape) {
    DistanceField3D::Shape result{
        .kind = core::ContractEnums::convert<DistanceField3D::ShapeKind>(shape.form, "form of a shape"),
        .center = shape.center,
        .rotation = shape.rotation,
        .size = shape.size,
        .rounding = shape.rounding,
        .radius = shape.radius,
        .height = shape.height,
        .tube = shape.tube,
        .level = shape.level,
    };
    if (shape.relief.amplitude != 0.0F) {
        const Generators3DClient::Noise& noise = shape.relief.noise;
        result.relief = DistanceField3D::Relief{.seed = noise.seed, .frequency = noise.frequency, .amplitude = shape.relief.amplitude, .fractal = GeneratorInputs3D::toFractal(noise)};
    }

    return result;
}

} // namespace haylen::procedural3d
