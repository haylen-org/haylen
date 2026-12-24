#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "OutpostPlugin.h"
#include "haylen/3d/procedural/BuildingMesher3D.hpp"
#include "haylen/3d/procedural/CityLayout3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Erosion3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/LSystem3D.hpp"
#include "haylen/3d/procedural/SpaceColonization3D.hpp"
#include "haylen/3d/procedural/SurfaceExtraction3D.hpp"
#include "haylen/3d/procedural/TreeMesher3D.hpp"
#include "haylen/3d/procedural/TreeSkeleton3D.hpp"
#include "haylen/3d/procedural/VoxelMesher3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Random.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::procedural3d {

// Plugins of every language make worlds through `haylen.procedural3d.Generators3D`, such as the outpost that a plugin of C puts on a hill.
class Generators3DServiceTest : public ::testing::Test {
  protected:
    static constexpr auto kCompleted = static_cast<std::uint32_t>(Generators3DClient::Outcome::Completed);
    static constexpr auto kUnsolved = static_cast<std::uint32_t>(Generators3DClient::Outcome::Unsolved);

    [[nodiscard]] const TestOutpostTable& getOutpost() const {
        return *static_cast<const TestOutpostTable*>(outpost.table);
    }

    [[nodiscard]] const TestOutpostWorld& getWorld() const {
        return *getOutpost().getWorld(outpost.self);
    }

    [[nodiscard]] bool waitForAnswers(std::uint32_t count) {
        return app.frameUntil([this, count] { return getWorld().answers >= count; });
    }

    [[nodiscard]] std::int32_t getBlock(int x, int y, int z) const {
        return std::span(getWorld().blocks)[static_cast<std::size_t>((z * TEST_OUTPOST_LAYERS + y) * TEST_OUTPOST_SIDE + x)];
    }

    [[nodiscard]] std::int32_t getRoom(int x, int y, int z) const {
        return std::span(getWorld().house)[static_cast<std::size_t>((z * TEST_OUTPOST_HOUSE_FLOORS + y) * TEST_OUTPOST_HOUSE_SIDE + x)];
    }

    // Every list of a geometry, a tree or a city in the types of the engine, so a test compares an answer with what the generator gives C++.
    template <typename Value> [[nodiscard]] static auto toValues(std::span<const Value> values) {
        std::vector<std::remove_cvref_t<decltype(core::ContractValues::fromC(values.front()))>> result;
        std::ranges::transform(values, std::back_inserter(result), [](const Value& value) { return core::ContractValues::fromC(value); });
        return result;
    }

    [[nodiscard]] static Geometry3D toGeometry(const Generators3DClient::Geometry& geometry) {
        Geometry3D result{.positions = toValues(geometry.positions), .normals = toValues(geometry.normals), .uvs = toValues(geometry.uvs), .colors = toValues(geometry.colors), .indices = {geometry.indices.begin(), geometry.indices.end()}};
        for (const HaylenProcedural3DGenerators3DGroup& group : geometry.groups) {
            result.groups.push_back({group.firstIndex, group.indexCount, group.material});
        }

        return result;
    }

    [[nodiscard]] static TreeSkeleton3D toSkeleton(const Generators3DClient::Tree& tree) {
        TreeSkeleton3D result;
        for (const HaylenProcedural3DGenerators3DTreeNode& node : tree.nodes) {
            result.nodes.push_back({core::ContractValues::fromC(node.position), node.parent < 0 ? TreeSkeleton3D::kNoParent : static_cast<std::uint32_t>(node.parent), node.radius});
        }

        for (const HaylenProcedural3DGenerators3DTreeLeaf& leaf : tree.leaves) {
            result.leaves.push_back({leaf.node, core::ContractValues::fromC(leaf.direction)});
        }

        return result;
    }

    [[nodiscard]] Generators3DClient getGenerators() {
        return app.engine().getClient<Generators3DClient>();
    }

    // Keeps the answer of a call that builds a geometry, or the sentence of one that failed.
    [[nodiscard]] HaylenCallback hearGeometry() {
        // clang-format off
        return core::ContractCallback::make<Generators3DClient::Built>([this](const Generators3DClient::Built& built) {
            message = built.message;
            geometry = toGeometry(built.geometry);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenCallback hearTree() {
        return core::ContractCallback::make<Generators3DClient::Grown>([this](const Generators3DClient::Grown& grown) { wood = toSkeleton(grown.tree); });
    }

    [[nodiscard]] Geometry3D takeGeometry() {
        EXPECT_TRUE(app.frameUntil([this] { return geometry.has_value(); }));
        EXPECT_EQ(message, "");
        return std::exchange(geometry, std::nullopt).value_or(Geometry3D{});
    }

    [[nodiscard]] TreeSkeleton3D takeTree() {
        EXPECT_TRUE(app.frameUntil([this] { return wood.has_value(); }));
        return std::exchange(wood, std::nullopt).value_or(TreeSkeleton3D{});
    }

    static void keepText(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-outpost", .entry = &haylen_plugin_c_outpost}}}};
    HaylenObject outpost = app.engine().findObject(core::Names::intern(TEST_OUTPOST_SERVICE));
    std::string message;
    std::optional<Geometry3D> geometry{};
    std::optional<TreeSkeleton3D> wood{};
    HaylenError failure{.user = &message, .write = &keepText};
};

TEST_F(Generators3DServiceTest, APluginWearsAHillAndTurnsItIntoBlocks) {
    ASSERT_EQ(getOutpost().makeGround(outpost.self, &failure), HAYLEN_RESULT_OK) << message;
    ASSERT_TRUE(waitForAnswers(2));
    const TestOutpostWorld& world = getWorld();
    ASSERT_EQ(world.groundOutcome, kCompleted) << static_cast<const char*>(world.sentence);
    ASSERT_EQ(world.blocksOutcome, kCompleted) << static_cast<const char*>(world.sentence);

    const std::span<const float> hill(world.hill);
    std::vector<float> expected(hill.begin(), hill.end());
    const Erosion3D::Rain rain{.seed = 11, .drops = 400, .radius = 2};
    static_cast<void>(Erosion3D::erode(expected, {.width = TEST_OUTPOST_SIDE, .depth = TEST_OUTPOST_SIDE}, {.rain = rain}));
    const std::span<const float> ground(world.ground);
    EXPECT_TRUE(std::ranges::equal(ground, expected));
    EXPECT_FALSE(std::ranges::equal(ground, hill));

    // Every column stands as high as the worn ground, with grass over dirt over stone, and the caves opened some of the stone alone.
    int caves = 0;
    for (int z = 0; z < TEST_OUTPOST_SIDE; ++z) {
        for (int x = 0; x < TEST_OUTPOST_SIDE; ++x) {
            const int top = static_cast<int>(std::floor(ground[static_cast<std::size_t>(z * TEST_OUTPOST_SIDE + x)] + 0.5F)) - 1;
            ASSERT_EQ(getBlock(x, top + 1, z), 0) << x << ", " << z;
            ASSERT_EQ(getBlock(x, top, z), TEST_OUTPOST_GRASS) << x << ", " << z;
            ASSERT_EQ(getBlock(x, top - 1, z), TEST_OUTPOST_DIRT) << x << ", " << z;
            for (int y = 0; y < top - 2; ++y) {
                caves += getBlock(x, y, z) == 0 ? 1 : 0;
            }
        }
    }

    EXPECT_GT(caves, 0);
}

TEST_F(Generators3DServiceTest, APluginBuildsAHouseWhoseRoomsNeverFloat) {
    ASSERT_EQ(getOutpost().buildHouse(outpost.self, &failure), HAYLEN_RESULT_OK) << message;
    ASSERT_TRUE(waitForAnswers(1));
    ASSERT_EQ(getWorld().houseOutcome, kCompleted) << static_cast<const char*>(getWorld().sentence);
    EXPECT_EQ(getRoom(0, 2, 0), 1);
    for (int z = 0; z < TEST_OUTPOST_HOUSE_SIDE; ++z) {
        for (int x = 0; x < TEST_OUTPOST_HOUSE_SIDE; ++x) {
            for (int y = 1; y < TEST_OUTPOST_HOUSE_FLOORS; ++y) {
                EXPECT_TRUE(getRoom(x, y, z) == 0 || getRoom(x, y - 1, z) == 1) << x << ", " << y << ", " << z;
            }
        }
    }

    ASSERT_EQ(getOutpost().buildImpossibleHouse(outpost.self, &failure), HAYLEN_RESULT_OK) << message;
    ASSERT_TRUE(waitForAnswers(2));
    EXPECT_EQ(getWorld().houseOutcome, kUnsolved);
    EXPECT_NE(std::string(static_cast<const char*>(getWorld().sentence)).find("Allow more attempts"), std::string::npos);
}

TEST_F(Generators3DServiceTest, RefusesAGroundWithoutAHeightForEachSample) {
    EXPECT_EQ(getOutpost().makeBrokenGround(outpost.self, &failure), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(message, "A ground of 18 by 17 samples has 289 heights. Give it one height for each sample.");
    app.frames(2);
    EXPECT_EQ(getWorld().answers, 0U);
}

TEST_F(Generators3DServiceTest, APluginRaisesTheBuildingThatItsPlanDescribes) {
    const std::array<HaylenVec2, 4> outline{{{0.0F, 0.0F}, {14.0F, 0.0F}, {14.0F, 9.0F}, {0.0F, 9.0F}}};
    const std::array plan{Generators3DClient::Outline::toC({.points = outline})};
    const Generators3DClient::BuildingOptions options{
        .plan = plan,
        .floors = 4,
        .floorHeight = 2.8F,
        .groundFloorHeight = 4.2F,
        .windows = {.size = {1.0F, 1.4F}, .sill = 0.8F, .spacing = 2.0F, .margin = 0.5F, .depth = 0.2F, .groundFloor = false},
        .roof = {.shape = Generators3DClient::RoofShape::Hip, .parapetHeight = 0.5F, .parapetWidth = 0.3F, .pitch = 0.7F, .overhang = 0.35F, .thickness = 0.1F},
    };
    getGenerators().meshBuilding(options, 0, hearGeometry());

    const std::vector<std::vector<math::Vec2>> expectedPlan{toValues(std::span<const HaylenVec2>(outline))};
    const BuildingMesher3D::Options expected{
        .floors = 4,
        .floorHeight = 2.8F,
        .groundFloorHeight = 4.2F,
        .windows = BuildingMesher3D::Windows{.size = {1.0F, 1.4F}, .sill = 0.8F, .spacing = 2.0F, .margin = 0.5F, .depth = 0.2F, .groundFloor = false},
        .roof = {.shape = BuildingMesher3D::RoofShape::Hip, .parapetHeight = 0.5F, .parapetWidth = 0.3F, .pitch = 0.7F, .overhang = 0.35F, .thickness = 0.1F},
    };
    EXPECT_EQ(takeGeometry(), BuildingMesher3D::build(expectedPlan, expected));
}

TEST_F(Generators3DServiceTest, APluginPlansACityWithItsGround) {
    const std::array<HaylenVec2, 4> outline{{{-150.0F, -100.0F}, {160.0F, -110.0F}, {150.0F, 120.0F}, {-140.0F, 100.0F}}};
    const Generators3DClient::CityOptions options{.outline = outline, .blockArea = 8000.0F, .streetWidth = 8.0F, .avenueWidth = 16.0F, .avenues = 2, .sidewalk = 2.5F, .lotArea = 500.0F, .minLotWidth = 9.0F, .variation = 0.3F, .irregularity = 0.5F, .seed = 12, .ground = true, .curb = 0.2F};
    std::vector<std::vector<math::Vec2>> outlines;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> places;
    // clang-format off
    const auto keep = [&](const Generators3DClient::Planned& planned) {
        for (const HaylenProcedural3DGenerators3DCityStreet& street : planned.streets) {
            outlines.push_back(toValues(Generators3DClient::CityStreet::fromC(street).outline));
        }

        for (const HaylenProcedural3DGenerators3DCityBlock& block : planned.blocks) {
            outlines.push_back(toValues(Generators3DClient::CityBlock::fromC(block).yard));
        }

        for (const HaylenProcedural3DGenerators3DCityLot& lot : planned.lots) {
            outlines.push_back(toValues(Generators3DClient::CityLot::fromC(lot).outline));
            places.emplace_back(lot.block, lot.front);
        }

        message = planned.message;
        geometry = toGeometry(planned.ground);
    };
    // clang-format on
    getGenerators().planCity(options, 0, core::ContractCallback::make<Generators3DClient::Planned>(keep));
    const Geometry3D ground = takeGeometry();

    math::Random random(12);
    const std::vector<math::Vec2> land = toValues(std::span<const HaylenVec2>(outline));
    const CityLayout3D city = CityLayout3D::plan({.outline = land, .blockArea = 8000.0F, .streetWidth = 8.0F, .avenueWidth = 16.0F, .avenues = 2, .sidewalk = 2.5F, .lotArea = 500.0F, .minLotWidth = 9.0F, .variation = 0.3F, .irregularity = 0.5F}, random);
    std::vector<std::vector<math::Vec2>> expected;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> expectedPlaces;
    std::ranges::transform(city.streets, std::back_inserter(expected), &CityLayout3D::Street::outline);
    std::ranges::transform(city.blocks, std::back_inserter(expected), &CityLayout3D::Block::yard);
    std::ranges::transform(city.lots, std::back_inserter(expected), &CityLayout3D::Lot::outline);
    std::ranges::transform(city.lots, std::back_inserter(expectedPlaces), [](const CityLayout3D::Lot& lot) { return std::pair(lot.block, lot.front); });
    EXPECT_FALSE(places.empty());
    EXPECT_EQ(outlines, expected);
    EXPECT_EQ(places, expectedPlaces);
    EXPECT_EQ(ground, city.buildGround({.curb = 0.2F}));
}

TEST_F(Generators3DServiceTest, APluginGrowsTreesAndGivesThemBarkAndLeaves) {
    const TreeSkeleton3D::Thickness thickness{.tipRadius = 0.02F, .exponent = 2.5F, .taper = 0.01F};
    const Generators3DClient::Thickness given{.tipRadius = 0.02F, .exponent = 2.5F, .taper = 0.01F};
    const std::array rules{Generators3DClient::PlantRule::toC({.symbol = "F", .text = "FF[+F&L][-F^L]", .weight = 2.0F}), Generators3DClient::PlantRule::toC({.symbol = "F", .text = "F[/F]F", .weight = 1.0F})};
    getGenerators().growPlant({.axiom = "FF", .rules = rules, .rounds = 3, .angle = 0.4F, .step = 0.2F, .lengthScale = 0.9F, .angleVariation = 0.1F, .stepVariation = 0.2F, .bend = 0.05F, .thickness = given, .seed = 3}, 0, hearTree());
    const TreeSkeleton3D bush = takeTree();
    math::Random bushRandom(3);
    ASSERT_FALSE(bush.leaves.empty());
    EXPECT_EQ(bush, LSystem3D::grow({.axiom = "FF", .rules = {{'F', "FF[+F&L][-F^L]", 2.0F}, {'F', "F[/F]F", 1.0F}}, .rounds = 3, .angle = 0.4F, .step = 0.2F, .lengthScale = 0.9F, .angleVariation = 0.1F, .stepVariation = 0.2F, .bend = 0.05F, .thickness = thickness}, bushRandom));

    const math::Box3D crown{{-1.0F, 1.0F, -1.2F}, {1.0F, 3.0F, 1.2F}};
    getGenerators().growTree({.crown = crown, .shape = Generators3DClient::CrownShape::Cone, .pointCount = 200, .root = {0.1F, 0.0F, 0.2F}, .segmentLength = 0.15F, .influenceDistance = 1.2F, .killDistance = 0.4F, .lift = 0.2F, .thickness = given, .seed = 8}, 0, hearTree());
    const TreeSkeleton3D tree = takeTree();
    math::Random treeRandom(8);
    EXPECT_EQ(tree, SpaceColonization3D::grow({.crown = crown, .shape = SpaceColonization3D::CrownShape::Cone, .pointCount = 200, .root = {0.1F, 0.0F, 0.2F}, .segmentLength = 0.15F, .influenceDistance = 1.2F, .killDistance = 0.4F, .lift = 0.2F, .thickness = thickness}, treeRandom));

    // The plugin hands back a tree in the form that it got.
    std::vector<HaylenProcedural3DGenerators3DTreeNode> nodes;
    for (const TreeSkeleton3D::Node& node : bush.nodes) {
        nodes.push_back(Generators3DClient::TreeNode::toC({.position = node.position, .parent = node.parent == TreeSkeleton3D::kNoParent ? -1 : static_cast<std::int32_t>(node.parent), .radius = node.radius}));
    }

    std::vector<HaylenProcedural3DGenerators3DTreeLeaf> leaves;
    for (const TreeSkeleton3D::Leaf& leaf : bush.leaves) {
        leaves.push_back(Generators3DClient::TreeLeaf::toC({.node = leaf.node, .direction = leaf.direction}));
    }

    const Generators3DClient::Leaves look{.cards = 2, .size = {0.2F, 0.3F}, .spacing = 0.1F, .maxRadius = 0.03F, .tilt = 0.8F, .variation = 0.3F, .roundness = 0.5F};
    getGenerators().meshTree({.nodes = nodes, .leaves = leaves}, {.sides = 7, .minRadius = 0.001F, .barkLength = 0.8F, .leaves = look, .seed = 21}, 0, hearGeometry());
    math::Random leafRandom(21);
    EXPECT_EQ(takeGeometry(), TreeMesher3D::build(bush, {.sides = 7, .minRadius = 0.001F, .barkLength = 0.8F, .leaves = TreeMesher3D::Leaves{.size = {0.2F, 0.3F}, .spacing = 0.1F, .maxRadius = 0.03F, .tilt = 0.8F, .variation = 0.3F, .cards = 2, .roundness = 0.5F}}, leafRandom));
}

// A box with the blocks around it gives the mesh of the chunk of a world, and one without them closes its sides.
TEST_F(Generators3DServiceTest, APluginMeshesBoxesOfBlocksThatMeetWithoutAFaceBetweenThem) {
    constexpr int kSide = 8;
    VoxelVolume3D volume({.voxelSize = 0.5F, .chunkSize = kSide});
    volume.fill({0, 0, 0}, {15, 3, 9}, 1);
    volume.fill({9, 4, 2}, {12, 6, 11}, 2);
    volume.setBlock({7, 4, 3}, 2);
    std::vector<std::int32_t> blocks;
    for (int z = -1; z <= kSide; ++z) {
        for (int y = -1; y <= kSide; ++y) {
            for (int x = -1; x <= kSide; ++x) {
                blocks.push_back(volume.getBlock({kSide + x, y, z}));
            }
        }
    }

    const math::Color glass{0.4F, 0.6F, 0.9F, 0.5F};
    const std::array kinds{Generators3DClient::BlockKind::toC({.top = 4, .side = 5, .bottom = 6, .color = math::Color::white()}), Generators3DClient::BlockKind::toC({.top = 7, .side = 7, .bottom = 7, .color = glass, .transparent = true})};
    const std::array<VoxelMesher3D::Kind, 2> expectedKinds{{{4, 5, 6}, {7, 7, 7, glass, true}}};
    getGenerators().meshBlocks({.width = kSide + 2, .height = kSide + 2, .depth = kSide + 2, .blocks = blocks}, {.x = kSide - 1, .y = -1, .z = -1, .spacing = 0.5F, .kinds = kinds, .occlusion = 0.4F, .merged = true, .bordered = true}, 0, hearGeometry());
    EXPECT_EQ(takeGeometry(), VoxelMesher3D::build(volume.copySection({1, 0, 0}), {.kinds = expectedKinds, .occlusion = 0.4F}));

    const std::vector<std::int32_t> slab(static_cast<std::size_t>(6 * 2 * 3), 1);
    getGenerators().meshBlocks({.width = 6, .height = 2, .depth = 3, .blocks = slab}, {.x = 10, .y = 20, .z = 30, .spacing = 2.0F, .kinds = kinds, .merged = true}, 0, hearGeometry());
    const Geometry3D closed = takeGeometry();
    EXPECT_EQ(closed.positions.size(), 24U);
    EXPECT_EQ(math::Box3D::bounds(closed.positions), (math::Box3D{{20.0F, 40.0F, 60.0F}, {32.0F, 44.0F, 66.0F}}));
}

TEST_F(Generators3DServiceTest, APluginDigsInASolidAndBuildsItsSurface) {
    using Shape = DistanceField3D::ShapeKind;
    const Generators3DClient::Field empty{.width = 21, .height = 17, .depth = 19, .spacing = 0.5F, .origin = {-5.0F, -4.0F, -4.5F}, .band = 1.5F};
    const math::Color paint{0.7F, 0.2F, 0.1F, 1.0F};
    const math::Quat turn = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.3F);
    const Generators3DClient::Noise noise{.seed = 9, .frequency = 0.3F, .basis = Generators3DClient::NoiseBasis::Simplex, .octaves = 2, .lacunarity = 2.0F, .gain = 0.5F};
    const std::array edits{
        Generators3DClient::FieldEdit::toC({.operation = Generators3DClient::FieldOperation::Add, .shape = {.form = Generators3DClient::FieldForm::Box, .center = {0.5F, 0.0F, 0.0F}, .rotation = turn, .size = {6.0F, 3.0F, 5.0F}, .rounding = 0.4F, .relief = {.amplitude = 0.3F, .noise = noise}}}),
        Generators3DClient::FieldEdit::toC({.operation = Generators3DClient::FieldOperation::Subtract, .shape = {.form = Generators3DClient::FieldForm::Capsule, .center = {0.0F, 1.0F, 0.0F}, .rotation = math::Quat::identity(), .radius = 0.8F, .height = 3.0F}, .blend = 0.5F, .painted = true, .color = paint}),
    };
    std::vector<float> values;
    std::vector<HaylenColor> colors;
    std::optional<math::Box3D> bounds;
    // clang-format off
    const auto keep = [&](const Generators3DClient::Edited& edited) {
        message = edited.message;
        values.assign(edited.values.begin(), edited.values.end());
        colors.assign(edited.colors.begin(), edited.colors.end());
        bounds = edited.changed ? std::optional(edited.bounds) : std::nullopt;
    };
    // clang-format on
    getGenerators().editField(empty, edits, 0, core::ContractCallback::make<Generators3DClient::Edited>(keep));
    ASSERT_TRUE(app.frameUntil([&values] { return !values.empty(); })) << message;

    DistanceField3D field({.width = 21, .height = 17, .depth = 19, .spacing = 0.5F, .origin = {-5.0F, -4.0F, -4.5F}, .band = 1.5F});
    const math::Noise3D::FractalOptions fractal{.basis = math::Noise3D::Basis::Simplex, .octaves = 2, .lacunarity = 2.0F, .gain = 0.5F};
    const std::optional<math::Box3D> added = field.apply({.shape = {.kind = Shape::Box, .center = {0.5F, 0.0F, 0.0F}, .rotation = turn, .size = {6.0F, 3.0F, 5.0F}, .rounding = 0.4F, .relief = DistanceField3D::Relief{.seed = 9, .frequency = 0.3F, .amplitude = 0.3F, .fractal = fractal}}});
    const std::optional<math::Box3D> cut = field.apply({.operation = DistanceField3D::Operation::Subtract, .shape = {.kind = Shape::Capsule, .center = {0.0F, 1.0F, 0.0F}, .radius = 0.8F, .height = 3.0F}, .blend = 0.5F, .color = paint});
    ASSERT_TRUE(added && cut);
    EXPECT_TRUE(std::ranges::equal(values, field.getValues()));
    EXPECT_TRUE(std::ranges::equal(toValues(std::span<const HaylenColor>(colors)), field.getColors()));
    EXPECT_EQ(bounds, added->merged(*cut));

    Generators3DClient::Field dug = empty;
    dug.values = values;
    dug.colors = colors;
    const math::Box3D half{{-5.0F, -4.0F, -4.5F}, {0.0F, 4.0F, 4.5F}};
    getGenerators().meshSurface(dug, {.method = Generators3DClient::SurfaceMethod::SurfaceNets, .level = 0.1F, .limited = true, .region = half}, 0, hearGeometry());
    const Geometry3D surface = takeGeometry();
    EXPECT_FALSE(surface.isEmpty());
    EXPECT_EQ(surface, SurfaceExtraction3D::extract(field, {.method = SurfaceExtraction3D::Method::SurfaceNets, .region = half, .level = 0.1F}));
}

TEST_F(Generators3DServiceTest, TellsAPluginWhyAGeneratorRefusesItsOptions) {
    getGenerators().meshBuilding({.floors = 1, .floorHeight = 3.0F}, 0, hearGeometry());
    ASSERT_TRUE(app.frameUntil([this] { return geometry.has_value(); }));
    EXPECT_TRUE(geometry->isEmpty());
    EXPECT_NE(message, "");

    const std::array<std::int32_t, 3> blocks{1, 1, 1};
    EXPECT_THROW(getGenerators().meshBlocks({.width = 2, .height = 2, .depth = 1, .blocks = blocks}, {.spacing = 1.0F}, 0, hearGeometry()), core::ContractError);
    const std::array rules{Generators3DClient::PlantRule::toC({.symbol = "FF", .text = "F", .weight = 1.0F})};
    EXPECT_THROW(getGenerators().growPlant({.axiom = "F", .rules = rules}, 0, hearTree()), core::ContractError);
}

} // namespace haylen::procedural3d
