// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `c8280e12a37959096c0a0dcb9bc6b91c7b8ee01dad709e756921aabea2ea58fc`.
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
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

// The client of the service `haylen.procedural3d.Generators3D`, which calls the table of its provider. The generators of 3D worlds: ground that rain and slides wear, boxes of tiles that fit together, boxes of blocks, buildings, cities, plants, trees and solids that shapes join and cut, with their meshes as plain lists of vertices and triangles. The work runs on the workers of the task pool, and each call answers once through its callback on the frame thread, unless its owner ended before. The same options and the same seed make the same world on every platform.
class Generators3DClient final {
  public:
    // How a generator ended.
    enum class Outcome : std::uint32_t {
        Completed,
        Unsolved,
        Failed,
    };

    // A side of a cell.
    enum class Direction : std::uint32_t {
        Right,
        Up,
        Back,
        Left,
        Down,
        Forward,
    };

    // The noise of each octave.
    enum class NoiseBasis : std::uint32_t {
        Perlin,
        Simplex,
        Value,
    };

    // How each octave shapes its noise before the sum.
    enum class NoiseFractal : std::uint32_t {
        Fbm,
        Billow,
        Ridged,
        PingPong,
    };

    // The shape of the roof of a building.
    enum class RoofShape : std::uint32_t {
        Flat,
        Gable,
        Hip,
    };

    // The shape of the crown of a tree inside its box.
    enum class CrownShape : std::uint32_t {
        Ellipsoid,
        Cone,
        Box,
    };

    // What a shape does to the solid of a field.
    enum class FieldOperation : std::uint32_t {
        Add,
        Subtract,
        Intersect,
        Paint,
    };

    // The form of a shape around its center.
    enum class FieldForm : std::uint32_t {
        Sphere,
        Box,
        Capsule,
        Cylinder,
        Torus,
        Plane,
        Noise,
    };

    // How the surface of a field becomes triangles.
    enum class SurfaceMethod : std::uint32_t {
        MarchingCubes,
        SurfaceNets,
    };

    // A grid of heights.
    struct Heights {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Heights";

        std::int32_t width{};
        std::int32_t depth{};
        float spacing{};
        std::span<const float> heights{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DHeights toC(const Heights& value) noexcept {
            HaylenProcedural3DGenerators3DHeights result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.depth = value.depth;
            result.spacing = value.spacing;
            result.heights = value.heights.data();
            result.heightsCount = value.heights.size();
            return result;
        }
        [[nodiscard]] static Heights fromC(const HaylenProcedural3DGenerators3DHeights& value) noexcept {
            Heights result;
            result.width = value.width;
            result.depth = value.depth;
            result.spacing = value.spacing;
            result.heights = value.heightsCount == 0 ? std::span<const float>() : std::span<const float>(value.heights, value.heightsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A box of cells that each hold a tile, the cells along `x` next to each other, then the rows along `y` and then the layers along `z`.
    struct TileGrid {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_GRID_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.TileGrid";

        std::int32_t width{};
        std::int32_t height{};
        std::int32_t depth{};
        std::span<const int32_t> tiles{};
        std::span<const int32_t> turns{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTileGrid toC(const TileGrid& value) noexcept {
            HaylenProcedural3DGenerators3DTileGrid result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.tiles = value.tiles.data();
            result.tilesCount = value.tiles.size();
            result.turns = value.turns.data();
            result.turnsCount = value.turns.size();
            return result;
        }
        [[nodiscard]] static TileGrid fromC(const HaylenProcedural3DGenerators3DTileGrid& value) noexcept {
            TileGrid result;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.tiles = value.tilesCount == 0 ? std::span<const int32_t>() : std::span<const int32_t>(value.tiles, value.tilesCount);
            result.turns = value.turnsCount == 0 ? std::span<const int32_t>() : std::span<const int32_t>(value.turns, value.turnsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A box of blocks in the order of `TileGrid`.
    struct Blocks {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCKS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Blocks";

        std::int32_t width{};
        std::int32_t height{};
        std::int32_t depth{};
        std::span<const int32_t> blocks{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DBlocks toC(const Blocks& value) noexcept {
            HaylenProcedural3DGenerators3DBlocks result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.blocks = value.blocks.data();
            result.blocksCount = value.blocks.size();
            return result;
        }
        [[nodiscard]] static Blocks fromC(const HaylenProcedural3DGenerators3DBlocks& value) noexcept {
            Blocks result;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.blocks = value.blocksCount == 0 ? std::span<const int32_t>() : std::span<const int32_t>(value.blocks, value.blocksCount);
            result.next = value.header.next;
            return result;
        }
    };

    // Noise in the space of the world.
    struct Noise {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Noise";

        std::uint64_t seed{};
        float frequency{};
        Generators3DClient::NoiseBasis basis{};
        Generators3DClient::NoiseFractal fractal{};
        std::int32_t octaves{};
        float lacunarity{};
        float gain{};
        float pingPongStrength{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DNoise toC(const Noise& value) noexcept {
            HaylenProcedural3DGenerators3DNoise result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.seed = value.seed;
            result.frequency = value.frequency;
            result.basis = static_cast<std::uint32_t>(value.basis);
            result.fractal = static_cast<std::uint32_t>(value.fractal);
            result.octaves = value.octaves;
            result.lacunarity = value.lacunarity;
            result.gain = value.gain;
            result.pingPongStrength = value.pingPongStrength;
            return result;
        }
        [[nodiscard]] static Noise fromC(const HaylenProcedural3DGenerators3DNoise& value) noexcept {
            Noise result;
            result.seed = value.seed;
            result.frequency = value.frequency;
            result.basis = static_cast<Generators3DClient::NoiseBasis>(value.basis);
            result.fractal = static_cast<Generators3DClient::NoiseFractal>(value.fractal);
            result.octaves = value.octaves;
            result.lacunarity = value.lacunarity;
            result.gain = value.gain;
            result.pingPongStrength = value.pingPongStrength;
            result.next = value.header.next;
            return result;
        }
    };

    // Drops of rain that run downhill, take ground where they run fast and leave it where they slow down.
    struct Rain {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_RAIN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Rain";

        std::uint64_t seed{};
        std::int32_t drops{};
        std::int32_t steps{};
        float inertia{};
        float capacity{};
        float erosion{};
        float deposition{};
        float gravity{};
        std::int32_t radius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DRain toC(const Rain& value) noexcept {
            HaylenProcedural3DGenerators3DRain result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.seed = value.seed;
            result.drops = value.drops;
            result.steps = value.steps;
            result.inertia = value.inertia;
            result.capacity = value.capacity;
            result.erosion = value.erosion;
            result.deposition = value.deposition;
            result.gravity = value.gravity;
            result.radius = value.radius;
            return result;
        }
        [[nodiscard]] static Rain fromC(const HaylenProcedural3DGenerators3DRain& value) noexcept {
            Rain result;
            result.seed = value.seed;
            result.drops = value.drops;
            result.steps = value.steps;
            result.inertia = value.inertia;
            result.capacity = value.capacity;
            result.erosion = value.erosion;
            result.deposition = value.deposition;
            result.gravity = value.gravity;
            result.radius = value.radius;
            result.next = value.header.next;
            return result;
        }
    };

    // Ground that slides where it stands too steep, which turns cliffs into slopes of rubble.
    struct Slides {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_SLIDES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Slides";

        std::int32_t passes{};
        float restAngle{};
        float rate{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DSlides toC(const Slides& value) noexcept {
            HaylenProcedural3DGenerators3DSlides result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.passes = value.passes;
            result.restAngle = value.restAngle;
            result.rate = value.rate;
            return result;
        }
        [[nodiscard]] static Slides fromC(const HaylenProcedural3DGenerators3DSlides& value) noexcept {
            Slides result;
            result.passes = value.passes;
            result.restAngle = value.restAngle;
            result.rate = value.rate;
            result.next = value.header.next;
            return result;
        }
    };

    // What wears the ground, the rain before the slides.
    struct ErosionOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_EROSION_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.ErosionOptions";

        Generators3DClient::Rain rain{};
        Generators3DClient::Slides slides{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DErosionOptions toC(const ErosionOptions& value) noexcept {
            HaylenProcedural3DGenerators3DErosionOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.rain = Generators3DClient::Rain::toC(value.rain);
            result.slides = Generators3DClient::Slides::toC(value.slides);
            return result;
        }
        [[nodiscard]] static ErosionOptions fromC(const HaylenProcedural3DGenerators3DErosionOptions& value) noexcept {
            ErosionOptions result;
            result.rain = Generators3DClient::Rain::fromC(value.rain);
            result.slides = Generators3DClient::Slides::fromC(value.slides);
            result.next = value.header.next;
            return result;
        }
    };

    // Worn ground, whose lists stay valid while the callback runs.
    struct Eroded {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_ERODED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Eroded";

        Generators3DClient::Outcome outcome{};
        std::span<const float> heights{};
        std::span<const float> worn{};
        std::span<const float> settled{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DEroded toC(const Eroded& value) noexcept {
            HaylenProcedural3DGenerators3DEroded result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.heights = value.heights.data();
            result.heightsCount = value.heights.size();
            result.worn = value.worn.data();
            result.wornCount = value.worn.size();
            result.settled = value.settled.data();
            result.settledCount = value.settled.size();
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Eroded fromC(const HaylenProcedural3DGenerators3DEroded& value) noexcept {
            Eroded result;
            result.outcome = static_cast<Generators3DClient::Outcome>(value.outcome);
            result.heights = value.heightsCount == 0 ? std::span<const float>() : std::span<const float>(value.heights, value.heightsCount);
            result.worn = value.wornCount == 0 ? std::span<const float>() : std::span<const float>(value.worn, value.wornCount);
            result.settled = value.settledCount == 0 ? std::span<const float>() : std::span<const float>(value.settled, value.settledCount);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // A name for each side of a tile as it stands without a turn, or of a box, where an empty text is no name.
    struct Sides {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_SIDES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Sides";

        std::string_view right{};
        std::string_view up{};
        std::string_view back{};
        std::string_view left{};
        std::string_view down{};
        std::string_view forward{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DSides toC(const Sides& value) noexcept {
            HaylenProcedural3DGenerators3DSides result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.right = haylen::core::ContractValues::toC(value.right);
            result.up = haylen::core::ContractValues::toC(value.up);
            result.back = haylen::core::ContractValues::toC(value.back);
            result.left = haylen::core::ContractValues::toC(value.left);
            result.down = haylen::core::ContractValues::toC(value.down);
            result.forward = haylen::core::ContractValues::toC(value.forward);
            return result;
        }
        [[nodiscard]] static Sides fromC(const HaylenProcedural3DGenerators3DSides& value) noexcept {
            Sides result;
            result.right = haylen::core::ContractValues::fromC(value.right);
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.back = haylen::core::ContractValues::fromC(value.back);
            result.left = haylen::core::ContractValues::fromC(value.left);
            result.down = haylen::core::ContractValues::fromC(value.down);
            result.forward = haylen::core::ContractValues::fromC(value.forward);
            result.next = value.header.next;
            return result;
        }
    };

    // A tile that the box may hold.
    struct Tile {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Tile";

        Generators3DClient::Sides sides{};
        std::int32_t turns{};
        float weight{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTile toC(const Tile& value) noexcept {
            HaylenProcedural3DGenerators3DTile result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sides = Generators3DClient::Sides::toC(value.sides);
            result.turns = value.turns;
            result.weight = value.weight;
            return result;
        }
        [[nodiscard]] static Tile fromC(const HaylenProcedural3DGenerators3DTile& value) noexcept {
            Tile result;
            result.sides = Generators3DClient::Sides::fromC(value.sides);
            result.turns = value.turns;
            result.weight = value.weight;
            result.next = value.header.next;
            return result;
        }
    };

    // Two names of sides that fit each other besides themselves, such as `wall` and `air`.
    struct Connection {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_CONNECTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Connection";

        std::string_view first{};
        std::string_view second{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DConnection toC(const Connection& value) noexcept {
            HaylenProcedural3DGenerators3DConnection result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.first = haylen::core::ContractValues::toC(value.first);
            result.second = haylen::core::ContractValues::toC(value.second);
            return result;
        }
        [[nodiscard]] static Connection fromC(const HaylenProcedural3DGenerators3DConnection& value) noexcept {
            Connection result;
            result.first = haylen::core::ContractValues::fromC(value.first);
            result.second = haylen::core::ContractValues::fromC(value.second);
            result.next = value.header.next;
            return result;
        }
    };

    // Two tiles that may sit next to each other, which holds from both of them.
    struct Pair {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_PAIR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Pair";

        std::int32_t first{};
        std::int32_t firstTurns{};
        std::int32_t second{};
        std::int32_t secondTurns{};
        Generators3DClient::Direction direction{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DPair toC(const Pair& value) noexcept {
            HaylenProcedural3DGenerators3DPair result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.first = value.first;
            result.firstTurns = value.firstTurns;
            result.second = value.second;
            result.secondTurns = value.secondTurns;
            result.direction = static_cast<std::uint32_t>(value.direction);
            return result;
        }
        [[nodiscard]] static Pair fromC(const HaylenProcedural3DGenerators3DPair& value) noexcept {
            Pair result;
            result.first = value.first;
            result.firstTurns = value.firstTurns;
            result.second = value.second;
            result.secondTurns = value.secondTurns;
            result.direction = static_cast<Generators3DClient::Direction>(value.direction);
            result.next = value.header.next;
            return result;
        }
    };

    // The axes that something holds for.
    struct Axes {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_AXES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Axes";

        bool x{};
        bool y{};
        bool z{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DAxes toC(const Axes& value) noexcept {
            HaylenProcedural3DGenerators3DAxes result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            return result;
        }
        [[nodiscard]] static Axes fromC(const HaylenProcedural3DGenerators3DAxes& value) noexcept {
            Axes result;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.next = value.header.next;
            return result;
        }
    };

    // Which tiles may sit next to which: by the names on their sides, by a sample or by single pairs. Tiles are numbered from 0.
    struct TileRules {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_RULES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.TileRules";

        std::span<const HaylenProcedural3DGenerators3DTile> tiles{};
        std::span<const HaylenProcedural3DGenerators3DConnection> connections{};
        std::span<const HaylenString> oneSided{};
        std::span<const HaylenString> aligned{};
        Generators3DClient::TileGrid sample{};
        std::span<const int32_t> sampleTurns{};
        std::span<const float> weights{};
        Generators3DClient::Axes periodicSample{};
        bool turned{};
        std::span<const HaylenProcedural3DGenerators3DPair> pairs{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTileRules toC(const TileRules& value) noexcept {
            HaylenProcedural3DGenerators3DTileRules result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tiles = value.tiles.data();
            result.tilesCount = value.tiles.size();
            result.connections = value.connections.data();
            result.connectionsCount = value.connections.size();
            result.oneSided = value.oneSided.data();
            result.oneSidedCount = value.oneSided.size();
            result.aligned = value.aligned.data();
            result.alignedCount = value.aligned.size();
            result.sample = Generators3DClient::TileGrid::toC(value.sample);
            result.sampleTurns = value.sampleTurns.data();
            result.sampleTurnsCount = value.sampleTurns.size();
            result.weights = value.weights.data();
            result.weightsCount = value.weights.size();
            result.periodicSample = Generators3DClient::Axes::toC(value.periodicSample);
            result.turned = value.turned;
            result.pairs = value.pairs.data();
            result.pairsCount = value.pairs.size();
            return result;
        }
        [[nodiscard]] static TileRules fromC(const HaylenProcedural3DGenerators3DTileRules& value) noexcept {
            TileRules result;
            result.tiles = value.tilesCount == 0 ? std::span<const HaylenProcedural3DGenerators3DTile>() : std::span<const HaylenProcedural3DGenerators3DTile>(value.tiles, value.tilesCount);
            result.connections = value.connectionsCount == 0 ? std::span<const HaylenProcedural3DGenerators3DConnection>() : std::span<const HaylenProcedural3DGenerators3DConnection>(value.connections, value.connectionsCount);
            result.oneSided = value.oneSidedCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.oneSided, value.oneSidedCount);
            result.aligned = value.alignedCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.aligned, value.alignedCount);
            result.sample = Generators3DClient::TileGrid::fromC(value.sample);
            result.sampleTurns = value.sampleTurnsCount == 0 ? std::span<const int32_t>() : std::span<const int32_t>(value.sampleTurns, value.sampleTurnsCount);
            result.weights = value.weightsCount == 0 ? std::span<const float>() : std::span<const float>(value.weights, value.weightsCount);
            result.periodicSample = Generators3DClient::Axes::fromC(value.periodicSample);
            result.turned = value.turned;
            result.pairs = value.pairsCount == 0 ? std::span<const HaylenProcedural3DGenerators3DPair>() : std::span<const HaylenProcedural3DGenerators3DPair>(value.pairs, value.pairsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The box that tiles fill, by the solver of wave function collapse.
    struct CollapseOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.CollapseOptions";

        std::int32_t width{};
        std::int32_t height{};
        std::int32_t depth{};
        Generators3DClient::Axes periodic{};
        Generators3DClient::Sides border{};
        Generators3DClient::TileGrid fixed{};
        std::int32_t attempts{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DCollapseOptions toC(const CollapseOptions& value) noexcept {
            HaylenProcedural3DGenerators3DCollapseOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.periodic = Generators3DClient::Axes::toC(value.periodic);
            result.border = Generators3DClient::Sides::toC(value.border);
            result.fixed = Generators3DClient::TileGrid::toC(value.fixed);
            result.attempts = value.attempts;
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static CollapseOptions fromC(const HaylenProcedural3DGenerators3DCollapseOptions& value) noexcept {
            CollapseOptions result;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.periodic = Generators3DClient::Axes::fromC(value.periodic);
            result.border = Generators3DClient::Sides::fromC(value.border);
            result.fixed = Generators3DClient::TileGrid::fromC(value.fixed);
            result.attempts = value.attempts;
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // A box of tiles, whose lists stay valid while the callback runs.
    struct Collapsed {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Collapsed";

        Generators3DClient::Outcome outcome{};
        Generators3DClient::TileGrid grid{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DCollapsed toC(const Collapsed& value) noexcept {
            HaylenProcedural3DGenerators3DCollapsed result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.grid = Generators3DClient::TileGrid::toC(value.grid);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Collapsed fromC(const HaylenProcedural3DGenerators3DCollapsed& value) noexcept {
            Collapsed result;
            result.outcome = static_cast<Generators3DClient::Outcome>(value.outcome);
            result.grid = Generators3DClient::TileGrid::fromC(value.grid);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // A layer of the ground, from the top of a column down.
    struct Layer {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_LAYER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Layer";

        std::int32_t block{};
        std::int32_t thickness{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DLayer toC(const Layer& value) noexcept {
            HaylenProcedural3DGenerators3DLayer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.block = value.block;
            result.thickness = value.thickness;
            return result;
        }
        [[nodiscard]] static Layer fromC(const HaylenProcedural3DGenerators3DLayer& value) noexcept {
            Layer result;
            result.block = value.block;
            result.thickness = value.thickness;
            result.next = value.header.next;
            return result;
        }
    };

    // A block that noise writes into the ground, such as ore, or air for caves.
    struct Veins {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_VEINS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Veins";

        std::int32_t block{};
        bool replacesOne{};
        std::int32_t replaced{};
        std::int32_t bottom{};
        std::int32_t top{};
        float level{};
        Generators3DClient::Noise noise{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DVeins toC(const Veins& value) noexcept {
            HaylenProcedural3DGenerators3DVeins result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.block = value.block;
            result.replacesOne = value.replacesOne;
            result.replaced = value.replaced;
            result.bottom = value.bottom;
            result.top = value.top;
            result.level = value.level;
            result.noise = Generators3DClient::Noise::toC(value.noise);
            return result;
        }
        [[nodiscard]] static Veins fromC(const HaylenProcedural3DGenerators3DVeins& value) noexcept {
            Veins result;
            result.block = value.block;
            result.replacesOne = value.replacesOne;
            result.replaced = value.replaced;
            result.bottom = value.bottom;
            result.top = value.top;
            result.level = value.level;
            result.noise = Generators3DClient::Noise::fromC(value.noise);
            result.next = value.header.next;
            return result;
        }
    };

    // The box of blocks that the ground fills, a part of a world that boxes next to each other continue.
    struct BlockOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.BlockOptions";

        std::int32_t x{};
        std::int32_t y{};
        std::int32_t z{};
        std::int32_t height{};
        std::span<const HaylenProcedural3DGenerators3DLayer> layers{};
        std::span<const HaylenProcedural3DGenerators3DVeins> veins{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DBlockOptions toC(const BlockOptions& value) noexcept {
            HaylenProcedural3DGenerators3DBlockOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.height = value.height;
            result.layers = value.layers.data();
            result.layersCount = value.layers.size();
            result.veins = value.veins.data();
            result.veinsCount = value.veins.size();
            return result;
        }
        [[nodiscard]] static BlockOptions fromC(const HaylenProcedural3DGenerators3DBlockOptions& value) noexcept {
            BlockOptions result;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.height = value.height;
            result.layers = value.layersCount == 0 ? std::span<const HaylenProcedural3DGenerators3DLayer>() : std::span<const HaylenProcedural3DGenerators3DLayer>(value.layers, value.layersCount);
            result.veins = value.veinsCount == 0 ? std::span<const HaylenProcedural3DGenerators3DVeins>() : std::span<const HaylenProcedural3DGenerators3DVeins>(value.veins, value.veinsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A box of blocks, whose list stays valid while the callback runs.
    struct Filled {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_FILLED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Filled";

        Generators3DClient::Outcome outcome{};
        Generators3DClient::Blocks blocks{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DFilled toC(const Filled& value) noexcept {
            HaylenProcedural3DGenerators3DFilled result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.blocks = Generators3DClient::Blocks::toC(value.blocks);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Filled fromC(const HaylenProcedural3DGenerators3DFilled& value) noexcept {
            Filled result;
            result.outcome = static_cast<Generators3DClient::Outcome>(value.outcome);
            result.blocks = Generators3DClient::Blocks::fromC(value.blocks);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // A closed outline on the ground, where the `x` of a point is `x` in the world and its `y` is `z`.
    struct Outline {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_OUTLINE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Outline";

        std::span<const HaylenVec2> points{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DOutline toC(const Outline& value) noexcept {
            HaylenProcedural3DGenerators3DOutline result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            return result;
        }
        [[nodiscard]] static Outline fromC(const HaylenProcedural3DGenerators3DOutline& value) noexcept {
            Outline result;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.points, value.pointsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A range of the indices of a geometry that draws with one material.
    struct Group {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_GROUP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Group";

        std::uint32_t firstIndex{};
        std::uint32_t indexCount{};
        std::uint32_t material{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DGroup toC(const Group& value) noexcept {
            HaylenProcedural3DGenerators3DGroup result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.firstIndex = value.firstIndex;
            result.indexCount = value.indexCount;
            result.material = value.material;
            return result;
        }
        [[nodiscard]] static Group fromC(const HaylenProcedural3DGenerators3DGroup& value) noexcept {
            Group result;
            result.firstIndex = value.firstIndex;
            result.indexCount = value.indexCount;
            result.material = value.material;
            result.next = value.header.next;
            return result;
        }
    };

    // The vertices and triangles that a generator built, in meters.
    struct Geometry {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_GEOMETRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Geometry";

        std::span<const HaylenVec3> positions{};
        std::span<const HaylenVec3> normals{};
        std::span<const HaylenVec2> uvs{};
        std::span<const HaylenColor> colors{};
        std::span<const uint32_t> indices{};
        std::span<const HaylenProcedural3DGenerators3DGroup> groups{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DGeometry toC(const Geometry& value) noexcept {
            HaylenProcedural3DGenerators3DGeometry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.positions = value.positions.data();
            result.positionsCount = value.positions.size();
            result.normals = value.normals.data();
            result.normalsCount = value.normals.size();
            result.uvs = value.uvs.data();
            result.uvsCount = value.uvs.size();
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            result.indices = value.indices.data();
            result.indicesCount = value.indices.size();
            result.groups = value.groups.data();
            result.groupsCount = value.groups.size();
            return result;
        }
        [[nodiscard]] static Geometry fromC(const HaylenProcedural3DGenerators3DGeometry& value) noexcept {
            Geometry result;
            result.positions = value.positionsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(value.positions, value.positionsCount);
            result.normals = value.normalsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(value.normals, value.normalsCount);
            result.uvs = value.uvsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.uvs, value.uvsCount);
            result.colors = value.colorsCount == 0 ? std::span<const HaylenColor>() : std::span<const HaylenColor>(value.colors, value.colorsCount);
            result.indices = value.indicesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.indices, value.indicesCount);
            result.groups = value.groupsCount == 0 ? std::span<const HaylenProcedural3DGenerators3DGroup>() : std::span<const HaylenProcedural3DGenerators3DGroup>(value.groups, value.groupsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A geometry, whose lists stay valid while the callback runs.
    struct Built {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_BUILT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Built";

        Generators3DClient::Outcome outcome{};
        Generators3DClient::Geometry geometry{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DBuilt toC(const Built& value) noexcept {
            HaylenProcedural3DGenerators3DBuilt result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.geometry = Generators3DClient::Geometry::toC(value.geometry);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Built fromC(const HaylenProcedural3DGenerators3DBuilt& value) noexcept {
            Built result;
            result.outcome = static_cast<Generators3DClient::Outcome>(value.outcome);
            result.geometry = Generators3DClient::Geometry::fromC(value.geometry);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The windows of a building. Every wall has as many beside each other as fit between its margins, in every floor.
    struct Windows {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_WINDOWS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Windows";

        haylen::math::Vec2 size{};
        float sill{};
        float spacing{};
        float margin{};
        float depth{};
        bool groundFloor{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DWindows toC(const Windows& value) noexcept {
            HaylenProcedural3DGenerators3DWindows result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.sill = value.sill;
            result.spacing = value.spacing;
            result.margin = value.margin;
            result.depth = value.depth;
            result.groundFloor = value.groundFloor;
            return result;
        }
        [[nodiscard]] static Windows fromC(const HaylenProcedural3DGenerators3DWindows& value) noexcept {
            Windows result;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.sill = value.sill;
            result.spacing = value.spacing;
            result.margin = value.margin;
            result.depth = value.depth;
            result.groundFloor = value.groundFloor;
            result.next = value.header.next;
            return result;
        }
    };

    // The roof of a building.
    struct Roof {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_ROOF_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Roof";

        Generators3DClient::RoofShape shape{};
        float parapetHeight{};
        float parapetWidth{};
        float pitch{};
        float overhang{};
        float thickness{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DRoof toC(const Roof& value) noexcept {
            HaylenProcedural3DGenerators3DRoof result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = static_cast<std::uint32_t>(value.shape);
            result.parapetHeight = value.parapetHeight;
            result.parapetWidth = value.parapetWidth;
            result.pitch = value.pitch;
            result.overhang = value.overhang;
            result.thickness = value.thickness;
            return result;
        }
        [[nodiscard]] static Roof fromC(const HaylenProcedural3DGenerators3DRoof& value) noexcept {
            Roof result;
            result.shape = static_cast<Generators3DClient::RoofShape>(value.shape);
            result.parapetHeight = value.parapetHeight;
            result.parapetWidth = value.parapetWidth;
            result.pitch = value.pitch;
            result.overhang = value.overhang;
            result.thickness = value.thickness;
            result.next = value.header.next;
            return result;
        }
    };

    // A building over a floor plan.
    struct BuildingOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_BUILDING_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.BuildingOptions";

        std::span<const HaylenProcedural3DGenerators3DOutline> plan{};
        std::int32_t floors{};
        float floorHeight{};
        float groundFloorHeight{};
        Generators3DClient::Windows windows{};
        Generators3DClient::Roof roof{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DBuildingOptions toC(const BuildingOptions& value) noexcept {
            HaylenProcedural3DGenerators3DBuildingOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.plan = value.plan.data();
            result.planCount = value.plan.size();
            result.floors = value.floors;
            result.floorHeight = value.floorHeight;
            result.groundFloorHeight = value.groundFloorHeight;
            result.windows = Generators3DClient::Windows::toC(value.windows);
            result.roof = Generators3DClient::Roof::toC(value.roof);
            return result;
        }
        [[nodiscard]] static BuildingOptions fromC(const HaylenProcedural3DGenerators3DBuildingOptions& value) noexcept {
            BuildingOptions result;
            result.plan = value.planCount == 0 ? std::span<const HaylenProcedural3DGenerators3DOutline>() : std::span<const HaylenProcedural3DGenerators3DOutline>(value.plan, value.planCount);
            result.floors = value.floors;
            result.floorHeight = value.floorHeight;
            result.groundFloorHeight = value.groundFloorHeight;
            result.windows = Generators3DClient::Windows::fromC(value.windows);
            result.roof = Generators3DClient::Roof::fromC(value.roof);
            result.next = value.header.next;
            return result;
        }
    };

    // The land of a city and how its streets and lots cut it.
    struct CityOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.CityOptions";

        std::span<const HaylenVec2> outline{};
        float blockArea{};
        float streetWidth{};
        float avenueWidth{};
        std::int32_t avenues{};
        float sidewalk{};
        float lotArea{};
        float minLotWidth{};
        float variation{};
        float irregularity{};
        std::uint64_t seed{};
        bool ground{};
        float curb{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DCityOptions toC(const CityOptions& value) noexcept {
            HaylenProcedural3DGenerators3DCityOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outline = value.outline.data();
            result.outlineCount = value.outline.size();
            result.blockArea = value.blockArea;
            result.streetWidth = value.streetWidth;
            result.avenueWidth = value.avenueWidth;
            result.avenues = value.avenues;
            result.sidewalk = value.sidewalk;
            result.lotArea = value.lotArea;
            result.minLotWidth = value.minLotWidth;
            result.variation = value.variation;
            result.irregularity = value.irregularity;
            result.seed = value.seed;
            result.ground = value.ground;
            result.curb = value.curb;
            return result;
        }
        [[nodiscard]] static CityOptions fromC(const HaylenProcedural3DGenerators3DCityOptions& value) noexcept {
            CityOptions result;
            result.outline = value.outlineCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.outline, value.outlineCount);
            result.blockArea = value.blockArea;
            result.streetWidth = value.streetWidth;
            result.avenueWidth = value.avenueWidth;
            result.avenues = value.avenues;
            result.sidewalk = value.sidewalk;
            result.lotArea = value.lotArea;
            result.minLotWidth = value.minLotWidth;
            result.variation = value.variation;
            result.irregularity = value.irregularity;
            result.seed = value.seed;
            result.ground = value.ground;
            result.curb = value.curb;
            result.next = value.header.next;
            return result;
        }
    };

    // A straight street.
    struct CityStreet {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_STREET_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.CityStreet";

        haylen::math::Vec2 from{};
        haylen::math::Vec2 to{};
        float width{};
        std::span<const HaylenVec2> outline{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DCityStreet toC(const CityStreet& value) noexcept {
            HaylenProcedural3DGenerators3DCityStreet result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.from = haylen::core::ContractValues::toC(value.from);
            result.to = haylen::core::ContractValues::toC(value.to);
            result.width = value.width;
            result.outline = value.outline.data();
            result.outlineCount = value.outline.size();
            return result;
        }
        [[nodiscard]] static CityStreet fromC(const HaylenProcedural3DGenerators3DCityStreet& value) noexcept {
            CityStreet result;
            result.from = haylen::core::ContractValues::fromC(value.from);
            result.to = haylen::core::ContractValues::fromC(value.to);
            result.width = value.width;
            result.outline = value.outlineCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.outline, value.outlineCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The land between the streets.
    struct CityBlock {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_BLOCK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.CityBlock";

        std::span<const HaylenVec2> outline{};
        std::span<const HaylenVec2> yard{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DCityBlock toC(const CityBlock& value) noexcept {
            HaylenProcedural3DGenerators3DCityBlock result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outline = value.outline.data();
            result.outlineCount = value.outline.size();
            result.yard = value.yard.data();
            result.yardCount = value.yard.size();
            return result;
        }
        [[nodiscard]] static CityBlock fromC(const HaylenProcedural3DGenerators3DCityBlock& value) noexcept {
            CityBlock result;
            result.outline = value.outlineCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.outline, value.outlineCount);
            result.yard = value.yardCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.yard, value.yardCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A piece of the yard of a block, on which `meshBuilding` raises a building.
    struct CityLot {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_CITY_LOT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.CityLot";

        std::span<const HaylenVec2> outline{};
        std::uint32_t block{};
        std::uint32_t front{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DCityLot toC(const CityLot& value) noexcept {
            HaylenProcedural3DGenerators3DCityLot result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outline = value.outline.data();
            result.outlineCount = value.outline.size();
            result.block = value.block;
            result.front = value.front;
            return result;
        }
        [[nodiscard]] static CityLot fromC(const HaylenProcedural3DGenerators3DCityLot& value) noexcept {
            CityLot result;
            result.outline = value.outlineCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.outline, value.outlineCount);
            result.block = value.block;
            result.front = value.front;
            result.next = value.header.next;
            return result;
        }
    };

    // A city, whose lists stay valid while the callback runs.
    struct Planned {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_PLANNED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Planned";

        Generators3DClient::Outcome outcome{};
        std::span<const HaylenProcedural3DGenerators3DCityStreet> streets{};
        std::span<const HaylenProcedural3DGenerators3DCityBlock> blocks{};
        std::span<const HaylenProcedural3DGenerators3DCityLot> lots{};
        Generators3DClient::Geometry ground{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DPlanned toC(const Planned& value) noexcept {
            HaylenProcedural3DGenerators3DPlanned result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.streets = value.streets.data();
            result.streetsCount = value.streets.size();
            result.blocks = value.blocks.data();
            result.blocksCount = value.blocks.size();
            result.lots = value.lots.data();
            result.lotsCount = value.lots.size();
            result.ground = Generators3DClient::Geometry::toC(value.ground);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Planned fromC(const HaylenProcedural3DGenerators3DPlanned& value) noexcept {
            Planned result;
            result.outcome = static_cast<Generators3DClient::Outcome>(value.outcome);
            result.streets = value.streetsCount == 0 ? std::span<const HaylenProcedural3DGenerators3DCityStreet>() : std::span<const HaylenProcedural3DGenerators3DCityStreet>(value.streets, value.streetsCount);
            result.blocks = value.blocksCount == 0 ? std::span<const HaylenProcedural3DGenerators3DCityBlock>() : std::span<const HaylenProcedural3DGenerators3DCityBlock>(value.blocks, value.blocksCount);
            result.lots = value.lotsCount == 0 ? std::span<const HaylenProcedural3DGenerators3DCityLot>() : std::span<const HaylenProcedural3DGenerators3DCityLot>(value.lots, value.lotsCount);
            result.ground = Generators3DClient::Geometry::fromC(value.ground);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // How thick wood grows from its tips down.
    struct Thickness {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_THICKNESS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Thickness";

        float tipRadius{};
        float exponent{};
        float taper{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DThickness toC(const Thickness& value) noexcept {
            HaylenProcedural3DGenerators3DThickness result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tipRadius = value.tipRadius;
            result.exponent = value.exponent;
            result.taper = value.taper;
            return result;
        }
        [[nodiscard]] static Thickness fromC(const HaylenProcedural3DGenerators3DThickness& value) noexcept {
            Thickness result;
            result.tipRadius = value.tipRadius;
            result.exponent = value.exponent;
            result.taper = value.taper;
            result.next = value.header.next;
            return result;
        }
    };

    // One text that a symbol turns into.
    struct PlantRule {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_PLANT_RULE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.PlantRule";

        std::string_view symbol{};
        std::string_view text{};
        float weight{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DPlantRule toC(const PlantRule& value) noexcept {
            HaylenProcedural3DGenerators3DPlantRule result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.symbol = haylen::core::ContractValues::toC(value.symbol);
            result.text = haylen::core::ContractValues::toC(value.text);
            result.weight = value.weight;
            return result;
        }
        [[nodiscard]] static PlantRule fromC(const HaylenProcedural3DGenerators3DPlantRule& value) noexcept {
            PlantRule result;
            result.symbol = haylen::core::ContractValues::fromC(value.symbol);
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.weight = value.weight;
            result.next = value.header.next;
            return result;
        }
    };

    // The rules of a plant and the pen that draws their last text. The symbols of the pen are `F` for a step of wood, `f` for a step without wood, `+` and `-` for a turn left and right, `&` and `^` for a pitch down and up, `\` and `/` for a roll left and right, `|` for a turn around, `[` and `]` around a branch and `L` for a leaf.
    struct PlantOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_PLANT_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.PlantOptions";

        std::string_view axiom{};
        std::span<const HaylenProcedural3DGenerators3DPlantRule> rules{};
        std::int32_t rounds{};
        float angle{};
        float step{};
        float lengthScale{};
        float angleVariation{};
        float stepVariation{};
        float bend{};
        Generators3DClient::Thickness thickness{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DPlantOptions toC(const PlantOptions& value) noexcept {
            HaylenProcedural3DGenerators3DPlantOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.axiom = haylen::core::ContractValues::toC(value.axiom);
            result.rules = value.rules.data();
            result.rulesCount = value.rules.size();
            result.rounds = value.rounds;
            result.angle = value.angle;
            result.step = value.step;
            result.lengthScale = value.lengthScale;
            result.angleVariation = value.angleVariation;
            result.stepVariation = value.stepVariation;
            result.bend = value.bend;
            result.thickness = Generators3DClient::Thickness::toC(value.thickness);
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static PlantOptions fromC(const HaylenProcedural3DGenerators3DPlantOptions& value) noexcept {
            PlantOptions result;
            result.axiom = haylen::core::ContractValues::fromC(value.axiom);
            result.rules = value.rulesCount == 0 ? std::span<const HaylenProcedural3DGenerators3DPlantRule>() : std::span<const HaylenProcedural3DGenerators3DPlantRule>(value.rules, value.rulesCount);
            result.rounds = value.rounds;
            result.angle = value.angle;
            result.step = value.step;
            result.lengthScale = value.lengthScale;
            result.angleVariation = value.angleVariation;
            result.stepVariation = value.stepVariation;
            result.bend = value.bend;
            result.thickness = Generators3DClient::Thickness::fromC(value.thickness);
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // The room that the crown of a tree fills. Points of light fill it, every tip grows toward the points closest to it, and a point goes out once wood came near.
    struct CrownOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_CROWN_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.CrownOptions";

        haylen::math::Box3D crown{};
        Generators3DClient::CrownShape shape{};
        std::int32_t pointCount{};
        std::span<const HaylenVec3> points{};
        haylen::math::Vec3 root{};
        float segmentLength{};
        float influenceDistance{};
        float killDistance{};
        float lift{};
        Generators3DClient::Thickness thickness{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DCrownOptions toC(const CrownOptions& value) noexcept {
            HaylenProcedural3DGenerators3DCrownOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.crown = haylen::core::ContractValues::toC(value.crown);
            result.shape = static_cast<std::uint32_t>(value.shape);
            result.pointCount = value.pointCount;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.root = haylen::core::ContractValues::toC(value.root);
            result.segmentLength = value.segmentLength;
            result.influenceDistance = value.influenceDistance;
            result.killDistance = value.killDistance;
            result.lift = value.lift;
            result.thickness = Generators3DClient::Thickness::toC(value.thickness);
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static CrownOptions fromC(const HaylenProcedural3DGenerators3DCrownOptions& value) noexcept {
            CrownOptions result;
            result.crown = haylen::core::ContractValues::fromC(value.crown);
            result.shape = static_cast<Generators3DClient::CrownShape>(value.shape);
            result.pointCount = value.pointCount;
            result.points = value.pointsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(value.points, value.pointsCount);
            result.root = haylen::core::ContractValues::fromC(value.root);
            result.segmentLength = value.segmentLength;
            result.influenceDistance = value.influenceDistance;
            result.killDistance = value.killDistance;
            result.lift = value.lift;
            result.thickness = Generators3DClient::Thickness::fromC(value.thickness);
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // A point of the wood of a tree.
    struct TreeNode {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_NODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.TreeNode";

        haylen::math::Vec3 position{};
        bool hasParent{};
        std::uint32_t parent{};
        float radius{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTreeNode toC(const TreeNode& value) noexcept {
            HaylenProcedural3DGenerators3DTreeNode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.hasParent = value.hasParent;
            result.parent = value.parent;
            result.radius = value.radius;
            return result;
        }
        [[nodiscard]] static TreeNode fromC(const HaylenProcedural3DGenerators3DTreeNode& value) noexcept {
            TreeNode result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.hasParent = value.hasParent;
            result.parent = value.parent;
            result.radius = value.radius;
            result.next = value.header.next;
            return result;
        }
    };

    // A leaf of a tree that a rule placed.
    struct TreeLeaf {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_LEAF_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.TreeLeaf";

        std::uint32_t node{};
        haylen::math::Vec3 direction{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTreeLeaf toC(const TreeLeaf& value) noexcept {
            HaylenProcedural3DGenerators3DTreeLeaf result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.node = value.node;
            result.direction = haylen::core::ContractValues::toC(value.direction);
            return result;
        }
        [[nodiscard]] static TreeLeaf fromC(const HaylenProcedural3DGenerators3DTreeLeaf& value) noexcept {
            TreeLeaf result;
            result.node = value.node;
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.next = value.header.next;
            return result;
        }
    };

    // The wood of a tree with its leaves, from a generator or from the caller.
    struct Tree {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Tree";

        std::span<const HaylenProcedural3DGenerators3DTreeNode> nodes{};
        std::span<const HaylenProcedural3DGenerators3DTreeLeaf> leaves{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTree toC(const Tree& value) noexcept {
            HaylenProcedural3DGenerators3DTree result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.nodes = value.nodes.data();
            result.nodesCount = value.nodes.size();
            result.leaves = value.leaves.data();
            result.leavesCount = value.leaves.size();
            return result;
        }
        [[nodiscard]] static Tree fromC(const HaylenProcedural3DGenerators3DTree& value) noexcept {
            Tree result;
            result.nodes = value.nodesCount == 0 ? std::span<const HaylenProcedural3DGenerators3DTreeNode>() : std::span<const HaylenProcedural3DGenerators3DTreeNode>(value.nodes, value.nodesCount);
            result.leaves = value.leavesCount == 0 ? std::span<const HaylenProcedural3DGenerators3DTreeLeaf>() : std::span<const HaylenProcedural3DGenerators3DTreeLeaf>(value.leaves, value.leavesCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A tree, whose lists stay valid while the callback runs.
    struct Grown {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_GROWN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Grown";

        Generators3DClient::Outcome outcome{};
        Generators3DClient::Tree tree{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DGrown toC(const Grown& value) noexcept {
            HaylenProcedural3DGenerators3DGrown result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.tree = Generators3DClient::Tree::toC(value.tree);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Grown fromC(const HaylenProcedural3DGenerators3DGrown& value) noexcept {
            Grown result;
            result.outcome = static_cast<Generators3DClient::Outcome>(value.outcome);
            result.tree = Generators3DClient::Tree::fromC(value.tree);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The leaves of a tree, flat cards with their stem at the bottom of their picture, along thin wood and wherever a rule placed one.
    struct Leaves {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_LEAVES_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Leaves";

        std::int32_t cards{};
        haylen::math::Vec2 size{};
        float spacing{};
        float maxRadius{};
        float tilt{};
        float variation{};
        float roundness{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DLeaves toC(const Leaves& value) noexcept {
            HaylenProcedural3DGenerators3DLeaves result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.cards = value.cards;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.spacing = value.spacing;
            result.maxRadius = value.maxRadius;
            result.tilt = value.tilt;
            result.variation = value.variation;
            result.roundness = value.roundness;
            return result;
        }
        [[nodiscard]] static Leaves fromC(const HaylenProcedural3DGenerators3DLeaves& value) noexcept {
            Leaves result;
            result.cards = value.cards;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.spacing = value.spacing;
            result.maxRadius = value.maxRadius;
            result.tilt = value.tilt;
            result.variation = value.variation;
            result.roundness = value.roundness;
            result.next = value.header.next;
            return result;
        }
    };

    // How the mesh of a tree looks.
    struct TreeMeshOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_TREE_MESH_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.TreeMeshOptions";

        std::int32_t sides{};
        float minRadius{};
        float barkLength{};
        Generators3DClient::Leaves leaves{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTreeMeshOptions toC(const TreeMeshOptions& value) noexcept {
            HaylenProcedural3DGenerators3DTreeMeshOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sides = value.sides;
            result.minRadius = value.minRadius;
            result.barkLength = value.barkLength;
            result.leaves = Generators3DClient::Leaves::toC(value.leaves);
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static TreeMeshOptions fromC(const HaylenProcedural3DGenerators3DTreeMeshOptions& value) noexcept {
            TreeMeshOptions result;
            result.sides = value.sides;
            result.minRadius = value.minRadius;
            result.barkLength = value.barkLength;
            result.leaves = Generators3DClient::Leaves::fromC(value.leaves);
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // How a block looks.
    struct BlockKind {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_KIND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.BlockKind";

        std::uint32_t top{};
        std::uint32_t side{};
        std::uint32_t bottom{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        bool transparent{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DBlockKind toC(const BlockKind& value) noexcept {
            HaylenProcedural3DGenerators3DBlockKind result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.top = value.top;
            result.side = value.side;
            result.bottom = value.bottom;
            result.color = haylen::core::ContractValues::toC(value.color);
            result.transparent = value.transparent;
            return result;
        }
        [[nodiscard]] static BlockKind fromC(const HaylenProcedural3DGenerators3DBlockKind& value) noexcept {
            BlockKind result;
            result.top = value.top;
            result.side = value.side;
            result.bottom = value.bottom;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.transparent = value.transparent;
            result.next = value.header.next;
            return result;
        }
    };

    // How the mesh of a box of blocks looks and where it lies.
    struct BlockMeshOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_MESH_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.BlockMeshOptions";

        std::int32_t x{};
        std::int32_t y{};
        std::int32_t z{};
        float spacing{};
        std::span<const HaylenProcedural3DGenerators3DBlockKind> kinds{};
        float occlusion{};
        bool merged{};
        bool bordered{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DBlockMeshOptions toC(const BlockMeshOptions& value) noexcept {
            HaylenProcedural3DGenerators3DBlockMeshOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.spacing = value.spacing;
            result.kinds = value.kinds.data();
            result.kindsCount = value.kinds.size();
            result.occlusion = value.occlusion;
            result.merged = value.merged;
            result.bordered = value.bordered;
            return result;
        }
        [[nodiscard]] static BlockMeshOptions fromC(const HaylenProcedural3DGenerators3DBlockMeshOptions& value) noexcept {
            BlockMeshOptions result;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.spacing = value.spacing;
            result.kinds = value.kindsCount == 0 ? std::span<const HaylenProcedural3DGenerators3DBlockKind>() : std::span<const HaylenProcedural3DGenerators3DBlockKind>(value.kinds, value.kindsCount);
            result.occlusion = value.occlusion;
            result.merged = value.merged;
            result.bordered = value.bordered;
            result.next = value.header.next;
            return result;
        }
    };

    // A solid of any form on a grid of samples, where each one holds its distance to the surface in meters, below 0 inside the solid. The samples lie in the order of `TileGrid`.
    struct Field {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Field";

        std::int32_t width{};
        std::int32_t height{};
        std::int32_t depth{};
        float spacing{};
        haylen::math::Vec3 origin{};
        float band{};
        std::span<const float> values{};
        std::span<const HaylenColor> colors{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DField toC(const Field& value) noexcept {
            HaylenProcedural3DGenerators3DField result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.spacing = value.spacing;
            result.origin = haylen::core::ContractValues::toC(value.origin);
            result.band = value.band;
            result.values = value.values.data();
            result.valuesCount = value.values.size();
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            return result;
        }
        [[nodiscard]] static Field fromC(const HaylenProcedural3DGenerators3DField& value) noexcept {
            Field result;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.spacing = value.spacing;
            result.origin = haylen::core::ContractValues::fromC(value.origin);
            result.band = value.band;
            result.values = value.valuesCount == 0 ? std::span<const float>() : std::span<const float>(value.values, value.valuesCount);
            result.colors = value.colorsCount == 0 ? std::span<const HaylenColor>() : std::span<const HaylenColor>(value.colors, value.colorsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // Noise that moves the surface of a shape out and in, sampled at the places of the world, so shapes side by side share it.
    struct Relief {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_RELIEF_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Relief";

        float amplitude{};
        Generators3DClient::Noise noise{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DRelief toC(const Relief& value) noexcept {
            HaylenProcedural3DGenerators3DRelief result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.amplitude = value.amplitude;
            result.noise = Generators3DClient::Noise::toC(value.noise);
            return result;
        }
        [[nodiscard]] static Relief fromC(const HaylenProcedural3DGenerators3DRelief& value) noexcept {
            Relief result;
            result.amplitude = value.amplitude;
            result.noise = Generators3DClient::Noise::fromC(value.noise);
            result.next = value.header.next;
            return result;
        }
    };

    // A shape around its center.
    struct FieldShape {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_SHAPE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.FieldShape";

        Generators3DClient::FieldForm form{};
        haylen::math::Vec3 center{};
        haylen::math::Quat rotation{};
        haylen::math::Vec3 size{};
        float rounding{};
        float radius{};
        float height{};
        float tube{};
        float level{};
        Generators3DClient::Relief relief{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DFieldShape toC(const FieldShape& value) noexcept {
            HaylenProcedural3DGenerators3DFieldShape result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.form = static_cast<std::uint32_t>(value.form);
            result.center = haylen::core::ContractValues::toC(value.center);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.size = haylen::core::ContractValues::toC(value.size);
            result.rounding = value.rounding;
            result.radius = value.radius;
            result.height = value.height;
            result.tube = value.tube;
            result.level = value.level;
            result.relief = Generators3DClient::Relief::toC(value.relief);
            return result;
        }
        [[nodiscard]] static FieldShape fromC(const HaylenProcedural3DGenerators3DFieldShape& value) noexcept {
            FieldShape result;
            result.form = static_cast<Generators3DClient::FieldForm>(value.form);
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.rounding = value.rounding;
            result.radius = value.radius;
            result.height = value.height;
            result.tube = value.tube;
            result.level = value.level;
            result.relief = Generators3DClient::Relief::fromC(value.relief);
            result.next = value.header.next;
            return result;
        }
    };

    // One edit of the solid of a field.
    struct FieldEdit {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_FIELD_EDIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.FieldEdit";

        Generators3DClient::FieldOperation operation{};
        Generators3DClient::FieldShape shape{};
        float blend{};
        bool painted{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DFieldEdit toC(const FieldEdit& value) noexcept {
            HaylenProcedural3DGenerators3DFieldEdit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.operation = static_cast<std::uint32_t>(value.operation);
            result.shape = Generators3DClient::FieldShape::toC(value.shape);
            result.blend = value.blend;
            result.painted = value.painted;
            result.color = haylen::core::ContractValues::toC(value.color);
            return result;
        }
        [[nodiscard]] static FieldEdit fromC(const HaylenProcedural3DGenerators3DFieldEdit& value) noexcept {
            FieldEdit result;
            result.operation = static_cast<Generators3DClient::FieldOperation>(value.operation);
            result.shape = Generators3DClient::FieldShape::fromC(value.shape);
            result.blend = value.blend;
            result.painted = value.painted;
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.next = value.header.next;
            return result;
        }
    };

    // The samples of a field after its edits, whose lists stay valid while the callback runs.
    struct Edited {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_EDITED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.Edited";

        Generators3DClient::Outcome outcome{};
        std::span<const float> values{};
        std::span<const HaylenColor> colors{};
        bool changed{};
        haylen::math::Box3D bounds{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DEdited toC(const Edited& value) noexcept {
            HaylenProcedural3DGenerators3DEdited result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.outcome = static_cast<std::uint32_t>(value.outcome);
            result.values = value.values.data();
            result.valuesCount = value.values.size();
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            result.changed = value.changed;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Edited fromC(const HaylenProcedural3DGenerators3DEdited& value) noexcept {
            Edited result;
            result.outcome = static_cast<Generators3DClient::Outcome>(value.outcome);
            result.values = value.valuesCount == 0 ? std::span<const float>() : std::span<const float>(value.values, value.valuesCount);
            result.colors = value.colorsCount == 0 ? std::span<const HaylenColor>() : std::span<const HaylenColor>(value.colors, value.colorsCount);
            result.changed = value.changed;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // Which part of the surface of a field to build and how.
    struct SurfaceOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL3D_GENERATORS3D_SURFACE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural3d.Generators3D.SurfaceOptions";

        Generators3DClient::SurfaceMethod method{};
        float level{};
        bool limited{};
        haylen::math::Box3D region{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DSurfaceOptions toC(const SurfaceOptions& value) noexcept {
            HaylenProcedural3DGenerators3DSurfaceOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.method = static_cast<std::uint32_t>(value.method);
            result.level = value.level;
            result.limited = value.limited;
            result.region = haylen::core::ContractValues::toC(value.region);
            return result;
        }
        [[nodiscard]] static SurfaceOptions fromC(const HaylenProcedural3DGenerators3DSurfaceOptions& value) noexcept {
            SurfaceOptions result;
            result.method = static_cast<Generators3DClient::SurfaceMethod>(value.method);
            result.level = value.level;
            result.limited = value.limited;
            result.region = haylen::core::ContractValues::fromC(value.region);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.procedural3d.Generators3D";

    Generators3DClient() = default;
    explicit Generators3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenProcedural3DGenerators3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void erode(const Generators3DClient::Heights& ground, const Generators3DClient::ErosionOptions& options, HaylenOwner owner, HaylenCallback eroded) const {
        const HaylenProcedural3DGenerators3DHeights groundValue = Generators3DClient::Heights::toC(ground);
        const HaylenProcedural3DGenerators3DErosionOptions optionsValue = Generators3DClient::ErosionOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->erode(self, &groundValue, &optionsValue, owner, eroded, failure.getError());
        failure.check(code, kName, "erode");
    }

    void collapseTiles(const Generators3DClient::TileRules& rules, const Generators3DClient::CollapseOptions& options, HaylenOwner owner, HaylenCallback collapsed) const {
        const HaylenProcedural3DGenerators3DTileRules rulesValue = Generators3DClient::TileRules::toC(rules);
        const HaylenProcedural3DGenerators3DCollapseOptions optionsValue = Generators3DClient::CollapseOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->collapseTiles(self, &rulesValue, &optionsValue, owner, collapsed, failure.getError());
        failure.check(code, kName, "collapseTiles");
    }

    void fillBlocks(const Generators3DClient::Heights& ground, const Generators3DClient::BlockOptions& options, HaylenOwner owner, HaylenCallback filled) const {
        const HaylenProcedural3DGenerators3DHeights groundValue = Generators3DClient::Heights::toC(ground);
        const HaylenProcedural3DGenerators3DBlockOptions optionsValue = Generators3DClient::BlockOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fillBlocks(self, &groundValue, &optionsValue, owner, filled, failure.getError());
        failure.check(code, kName, "fillBlocks");
    }

    void meshBuilding(const Generators3DClient::BuildingOptions& options, HaylenOwner owner, HaylenCallback built) const {
        const HaylenProcedural3DGenerators3DBuildingOptions optionsValue = Generators3DClient::BuildingOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->meshBuilding(self, &optionsValue, owner, built, failure.getError());
        failure.check(code, kName, "meshBuilding");
    }

    void planCity(const Generators3DClient::CityOptions& options, HaylenOwner owner, HaylenCallback planned) const {
        const HaylenProcedural3DGenerators3DCityOptions optionsValue = Generators3DClient::CityOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->planCity(self, &optionsValue, owner, planned, failure.getError());
        failure.check(code, kName, "planCity");
    }

    void growPlant(const Generators3DClient::PlantOptions& options, HaylenOwner owner, HaylenCallback grown) const {
        const HaylenProcedural3DGenerators3DPlantOptions optionsValue = Generators3DClient::PlantOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->growPlant(self, &optionsValue, owner, grown, failure.getError());
        failure.check(code, kName, "growPlant");
    }

    void growTree(const Generators3DClient::CrownOptions& options, HaylenOwner owner, HaylenCallback grown) const {
        const HaylenProcedural3DGenerators3DCrownOptions optionsValue = Generators3DClient::CrownOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->growTree(self, &optionsValue, owner, grown, failure.getError());
        failure.check(code, kName, "growTree");
    }

    void meshTree(const Generators3DClient::Tree& tree, const Generators3DClient::TreeMeshOptions& options, HaylenOwner owner, HaylenCallback built) const {
        const HaylenProcedural3DGenerators3DTree treeValue = Generators3DClient::Tree::toC(tree);
        const HaylenProcedural3DGenerators3DTreeMeshOptions optionsValue = Generators3DClient::TreeMeshOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->meshTree(self, &treeValue, &optionsValue, owner, built, failure.getError());
        failure.check(code, kName, "meshTree");
    }

    void meshBlocks(const Generators3DClient::Blocks& blocks, const Generators3DClient::BlockMeshOptions& options, HaylenOwner owner, HaylenCallback built) const {
        const HaylenProcedural3DGenerators3DBlocks blocksValue = Generators3DClient::Blocks::toC(blocks);
        const HaylenProcedural3DGenerators3DBlockMeshOptions optionsValue = Generators3DClient::BlockMeshOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->meshBlocks(self, &blocksValue, &optionsValue, owner, built, failure.getError());
        failure.check(code, kName, "meshBlocks");
    }

    void editField(const Generators3DClient::Field& field, std::span<const HaylenProcedural3DGenerators3DFieldEdit> edits, HaylenOwner owner, HaylenCallback edited) const {
        const HaylenProcedural3DGenerators3DField fieldValue = Generators3DClient::Field::toC(field);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->editField(self, &fieldValue, edits.data(), edits.size(), owner, edited, failure.getError());
        failure.check(code, kName, "editField");
    }

    void meshSurface(const Generators3DClient::Field& field, const Generators3DClient::SurfaceOptions& options, HaylenOwner owner, HaylenCallback built) const {
        const HaylenProcedural3DGenerators3DField fieldValue = Generators3DClient::Field::toC(field);
        const HaylenProcedural3DGenerators3DSurfaceOptions optionsValue = Generators3DClient::SurfaceOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->meshSurface(self, &fieldValue, &optionsValue, owner, built, failure.getError());
        failure.check(code, kName, "meshSurface");
    }

  private:
    const HaylenProcedural3DGenerators3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::Outcome> : EnumTable<haylen::procedural3d::Generators3DClient::Outcome> {
    static constexpr std::array<Entry, 3> kNames{{{"completed", Value::Completed}, {"unsolved", Value::Unsolved}, {"failed", Value::Failed}}};
};

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::Direction> : EnumTable<haylen::procedural3d::Generators3DClient::Direction> {
    static constexpr std::array<Entry, 6> kNames{{{"right", Value::Right}, {"up", Value::Up}, {"back", Value::Back}, {"left", Value::Left}, {"down", Value::Down}, {"forward", Value::Forward}}};
};

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::NoiseBasis> : EnumTable<haylen::procedural3d::Generators3DClient::NoiseBasis> {
    static constexpr std::array<Entry, 3> kNames{{{"perlin", Value::Perlin}, {"simplex", Value::Simplex}, {"value", Value::Value}}};
};

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::NoiseFractal> : EnumTable<haylen::procedural3d::Generators3DClient::NoiseFractal> {
    static constexpr std::array<Entry, 4> kNames{{{"fbm", Value::Fbm}, {"billow", Value::Billow}, {"ridged", Value::Ridged}, {"pingPong", Value::PingPong}}};
};

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::RoofShape> : EnumTable<haylen::procedural3d::Generators3DClient::RoofShape> {
    static constexpr std::array<Entry, 3> kNames{{{"flat", Value::Flat}, {"gable", Value::Gable}, {"hip", Value::Hip}}};
};

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::CrownShape> : EnumTable<haylen::procedural3d::Generators3DClient::CrownShape> {
    static constexpr std::array<Entry, 3> kNames{{{"ellipsoid", Value::Ellipsoid}, {"cone", Value::Cone}, {"box", Value::Box}}};
};

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::FieldOperation> : EnumTable<haylen::procedural3d::Generators3DClient::FieldOperation> {
    static constexpr std::array<Entry, 4> kNames{{{"add", Value::Add}, {"subtract", Value::Subtract}, {"intersect", Value::Intersect}, {"paint", Value::Paint}}};
};

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::FieldForm> : EnumTable<haylen::procedural3d::Generators3DClient::FieldForm> {
    static constexpr std::array<Entry, 7> kNames{{{"sphere", Value::Sphere}, {"box", Value::Box}, {"capsule", Value::Capsule}, {"cylinder", Value::Cylinder}, {"torus", Value::Torus}, {"plane", Value::Plane}, {"noise", Value::Noise}}};
};

template <> struct EnumNames<haylen::procedural3d::Generators3DClient::SurfaceMethod> : EnumTable<haylen::procedural3d::Generators3DClient::SurfaceMethod> {
    static constexpr std::array<Entry, 2> kNames{{{"marchingCubes", Value::MarchingCubes}, {"surfaceNets", Value::SurfaceNets}}};
};

} // namespace haylen::core
