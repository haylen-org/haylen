// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `79a44c22f82057d61a73c9962923657de8e38b4c06e926ff4cbca395d4d086b9`.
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

namespace haylen::procedural3d {

// The client of the service `haylen.procedural3d.Generators3D`, which calls the table of its provider. The generators of 3D worlds that make no mesh: ground that rain and slides wear, boxes of tiles that fit together and boxes of blocks. The work runs on the workers of the task pool, and each call answers once through its callback on the frame thread, unless its owner ended before. The same options and the same seed make the same world on every platform.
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

    // A grid of heights.
    struct Heights {
        std::int32_t width{};
        std::int32_t depth{};
        float spacing{};
        std::span<const float> heights{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DHeights toC(const Heights& value) noexcept {
            HaylenProcedural3DGenerators3DHeights result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_HEIGHTS_TYPE;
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
        std::int32_t width{};
        std::int32_t height{};
        std::int32_t depth{};
        std::span<const int32_t> tiles{};
        std::span<const int32_t> turns{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTileGrid toC(const TileGrid& value) noexcept {
            HaylenProcedural3DGenerators3DTileGrid result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_GRID_TYPE;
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
        std::int32_t width{};
        std::int32_t height{};
        std::int32_t depth{};
        std::span<const int32_t> blocks{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DBlocks toC(const Blocks& value) noexcept {
            HaylenProcedural3DGenerators3DBlocks result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCKS_TYPE;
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
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_NOISE_TYPE;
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
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_RAIN_TYPE;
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
        std::int32_t passes{};
        float restAngle{};
        float rate{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DSlides toC(const Slides& value) noexcept {
            HaylenProcedural3DGenerators3DSlides result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_SLIDES_TYPE;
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
        Generators3DClient::Rain rain{};
        Generators3DClient::Slides slides{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DErosionOptions toC(const ErosionOptions& value) noexcept {
            HaylenProcedural3DGenerators3DErosionOptions result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_EROSION_OPTIONS_TYPE;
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
        Generators3DClient::Outcome outcome{};
        std::span<const float> heights{};
        std::span<const float> worn{};
        std::span<const float> settled{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DEroded toC(const Eroded& value) noexcept {
            HaylenProcedural3DGenerators3DEroded result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_ERODED_TYPE;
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
        std::string_view right{};
        std::string_view up{};
        std::string_view back{};
        std::string_view left{};
        std::string_view down{};
        std::string_view forward{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DSides toC(const Sides& value) noexcept {
            HaylenProcedural3DGenerators3DSides result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_SIDES_TYPE;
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
        Generators3DClient::Sides sides{};
        std::int32_t turns{};
        float weight{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DTile toC(const Tile& value) noexcept {
            HaylenProcedural3DGenerators3DTile result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_TYPE;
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
        std::string_view first{};
        std::string_view second{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DConnection toC(const Connection& value) noexcept {
            HaylenProcedural3DGenerators3DConnection result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_CONNECTION_TYPE;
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
        std::int32_t first{};
        std::int32_t firstTurns{};
        std::int32_t second{};
        std::int32_t secondTurns{};
        Generators3DClient::Direction direction{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DPair toC(const Pair& value) noexcept {
            HaylenProcedural3DGenerators3DPair result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_PAIR_TYPE;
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
        bool x{};
        bool y{};
        bool z{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DAxes toC(const Axes& value) noexcept {
            HaylenProcedural3DGenerators3DAxes result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_AXES_TYPE;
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
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_TILE_RULES_TYPE;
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
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSE_OPTIONS_TYPE;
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
        Generators3DClient::Outcome outcome{};
        Generators3DClient::TileGrid grid{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DCollapsed toC(const Collapsed& value) noexcept {
            HaylenProcedural3DGenerators3DCollapsed result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_COLLAPSED_TYPE;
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
        std::int32_t block{};
        std::int32_t thickness{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DLayer toC(const Layer& value) noexcept {
            HaylenProcedural3DGenerators3DLayer result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_LAYER_TYPE;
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
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_VEINS_TYPE;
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
        std::int32_t x{};
        std::int32_t y{};
        std::int32_t z{};
        std::int32_t height{};
        std::span<const HaylenProcedural3DGenerators3DLayer> layers{};
        std::span<const HaylenProcedural3DGenerators3DVeins> veins{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DBlockOptions toC(const BlockOptions& value) noexcept {
            HaylenProcedural3DGenerators3DBlockOptions result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_BLOCK_OPTIONS_TYPE;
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
        Generators3DClient::Outcome outcome{};
        Generators3DClient::Blocks blocks{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural3DGenerators3DFilled toC(const Filled& value) noexcept {
            HaylenProcedural3DGenerators3DFilled result{};
            result.header.type = HAYLEN_PROCEDURAL3D_GENERATORS3D_FILLED_TYPE;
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

} // namespace haylen::core
