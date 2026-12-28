// The command "haylen engine contract" generates this file from `engine/contract/procedural2d.json`, and the digest of the rest of the file is `abbcbcda8a9e1296fcd5f22803feb2dd95ac38ca72a5ee35346c640d465d416b`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/procedural/DungeonMethod2D.hpp"
#include "haylen/2d/procedural/MazeAlgorithm2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenProcedural2D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::procedural2d {

// The client of the service `haylen.procedural2d.Generators2D`, which calls the table of its provider. Makes the grids of 2D maps. The cells of a grid that a call answers stay valid until the next call of the service.
class Generators2DClient final {
  public:
    // A grid of cells by rows, where the maps of walls hold 1 for walls and 0 for floors.
    struct Grid {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL2D_GENERATORS2D_GRID_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural2d.Generators2D.Grid";

        std::int32_t width{};
        std::int32_t height{};
        std::span<const int32_t> cells{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural2DGenerators2DGrid toC(const Grid& value) noexcept {
            HaylenProcedural2DGenerators2DGrid result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.cells = value.cells.data();
            result.cellsCount = value.cells.size();
            return result;
        }
        [[nodiscard]] static Grid fromC(const HaylenProcedural2DGenerators2DGrid& value) noexcept {
            Grid result;
            result.width = value.width;
            result.height = value.height;
            result.cells = value.cellsCount == 0 ? std::span<const int32_t>() : std::span<const int32_t>(value.cells, value.cellsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // How a cellular automaton grows a cave: random walls smoothed by counting the walls around each cell.
    struct CaveOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL2D_GENERATORS2D_CAVE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural2d.Generators2D.CaveOptions";

        std::int32_t width{};
        std::int32_t height{};
        float fillChance{};
        std::int32_t steps{};
        std::int32_t birthLimit{};
        std::int32_t survivalLimit{};
        bool solidBorder{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural2DGenerators2DCaveOptions toC(const CaveOptions& value) noexcept {
            HaylenProcedural2DGenerators2DCaveOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.fillChance = value.fillChance;
            result.steps = value.steps;
            result.birthLimit = value.birthLimit;
            result.survivalLimit = value.survivalLimit;
            result.solidBorder = value.solidBorder;
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static CaveOptions fromC(const HaylenProcedural2DGenerators2DCaveOptions& value) noexcept {
            CaveOptions result;
            result.width = value.width;
            result.height = value.height;
            result.fillChance = value.fillChance;
            result.steps = value.steps;
            result.birthLimit = value.birthLimit;
            result.survivalLimit = value.survivalLimit;
            result.solidBorder = value.solidBorder;
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // How random walkers carve winding caves from the center until a share of the map is open. The outermost cells stay walls.
    struct WalkOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL2D_GENERATORS2D_WALK_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural2d.Generators2D.WalkOptions";

        std::int32_t width{};
        std::int32_t height{};
        float coverage{};
        std::int32_t walkers{};
        std::int32_t maxSteps{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural2DGenerators2DWalkOptions toC(const WalkOptions& value) noexcept {
            HaylenProcedural2DGenerators2DWalkOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.coverage = value.coverage;
            result.walkers = value.walkers;
            result.maxSteps = value.maxSteps;
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static WalkOptions fromC(const HaylenProcedural2DGenerators2DWalkOptions& value) noexcept {
            WalkOptions result;
            result.width = value.width;
            result.height = value.height;
            result.coverage = value.coverage;
            result.walkers = value.walkers;
            result.maxSteps = value.maxSteps;
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // How a dungeon lays out rooms joined by corridors, so every room reaches every other one.
    struct DungeonOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL2D_GENERATORS2D_DUNGEON_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural2d.Generators2D.DungeonOptions";

        DungeonMethod2D method{};
        std::int32_t width{};
        std::int32_t height{};
        std::int32_t minimumRoomSize{};
        std::int32_t maximumRoomSize{};
        std::int32_t minimumLeafSize{};
        std::int32_t maximumRooms{};
        std::int32_t roomAttempts{};
        std::int32_t padding{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural2DGenerators2DDungeonOptions toC(const DungeonOptions& value) noexcept {
            HaylenProcedural2DGenerators2DDungeonOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.method = static_cast<std::uint32_t>(value.method);
            result.width = value.width;
            result.height = value.height;
            result.minimumRoomSize = value.minimumRoomSize;
            result.maximumRoomSize = value.maximumRoomSize;
            result.minimumLeafSize = value.minimumLeafSize;
            result.maximumRooms = value.maximumRooms;
            result.roomAttempts = value.roomAttempts;
            result.padding = value.padding;
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static DungeonOptions fromC(const HaylenProcedural2DGenerators2DDungeonOptions& value) noexcept {
            DungeonOptions result;
            result.method = static_cast<DungeonMethod2D>(value.method);
            result.width = value.width;
            result.height = value.height;
            result.minimumRoomSize = value.minimumRoomSize;
            result.maximumRoomSize = value.maximumRoomSize;
            result.minimumLeafSize = value.minimumLeafSize;
            result.maximumRooms = value.maximumRooms;
            result.roomAttempts = value.roomAttempts;
            result.padding = value.padding;
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // A room of a dungeon, in cells.
    struct Room {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL2D_GENERATORS2D_ROOM_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural2d.Generators2D.Room";

        std::int32_t x{};
        std::int32_t y{};
        std::int32_t width{};
        std::int32_t height{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural2DGenerators2DRoom toC(const Room& value) noexcept {
            HaylenProcedural2DGenerators2DRoom result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.x = value.x;
            result.y = value.y;
            result.width = value.width;
            result.height = value.height;
            return result;
        }
        [[nodiscard]] static Room fromC(const HaylenProcedural2DGenerators2DRoom& value) noexcept {
            Room result;
            result.x = value.x;
            result.y = value.y;
            result.width = value.width;
            result.height = value.height;
            result.next = value.header.next;
            return result;
        }
    };

    // How a maze is carved.
    struct MazeOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL2D_GENERATORS2D_MAZE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural2d.Generators2D.MazeOptions";

        std::int32_t columns{};
        std::int32_t rows{};
        MazeAlgorithm2D algorithm{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural2DGenerators2DMazeOptions toC(const MazeOptions& value) noexcept {
            HaylenProcedural2DGenerators2DMazeOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.columns = value.columns;
            result.rows = value.rows;
            result.algorithm = static_cast<std::uint32_t>(value.algorithm);
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static MazeOptions fromC(const HaylenProcedural2DGenerators2DMazeOptions& value) noexcept {
            MazeOptions result;
            result.columns = value.columns;
            result.rows = value.rows;
            result.algorithm = static_cast<MazeAlgorithm2D>(value.algorithm);
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // How a grid follows the neighbors of a sample, the simple tiled model of wave function collapse.
    struct CollapseOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL2D_GENERATORS2D_COLLAPSE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural2d.Generators2D.CollapseOptions";

        std::int32_t width{};
        std::int32_t height{};
        bool periodic{};
        std::int32_t attempts{};
        std::uint64_t seed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural2DGenerators2DCollapseOptions toC(const CollapseOptions& value) noexcept {
            HaylenProcedural2DGenerators2DCollapseOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.periodic = value.periodic;
            result.attempts = value.attempts;
            result.seed = value.seed;
            return result;
        }
        [[nodiscard]] static CollapseOptions fromC(const HaylenProcedural2DGenerators2DCollapseOptions& value) noexcept {
            CollapseOptions result;
            result.width = value.width;
            result.height = value.height;
            result.periodic = value.periodic;
            result.attempts = value.attempts;
            result.seed = value.seed;
            result.next = value.header.next;
            return result;
        }
    };

    // How the cells of one terrain turn into the variants of an autotile.
    struct AutotileOptions {
        static constexpr std::uint64_t kType = HAYLEN_PROCEDURAL2D_GENERATORS2D_AUTOTILE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.procedural2d.Generators2D.AutotileOptions";

        std::int32_t value{};
        bool corners{};
        bool edgesMatch{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenProcedural2DGenerators2DAutotileOptions toC(const AutotileOptions& value) noexcept {
            HaylenProcedural2DGenerators2DAutotileOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.value = value.value;
            result.corners = value.corners;
            result.edgesMatch = value.edgesMatch;
            return result;
        }
        [[nodiscard]] static AutotileOptions fromC(const HaylenProcedural2DGenerators2DAutotileOptions& value) noexcept {
            AutotileOptions result;
            result.value = value.value;
            result.corners = value.corners;
            result.edgesMatch = value.edgesMatch;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.procedural2d.Generators2D";

    Generators2DClient() = default;
    explicit Generators2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenProcedural2DGenerators2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Generators2DClient::Grid generateCave(const Generators2DClient::CaveOptions& options) const {
        const HaylenProcedural2DGenerators2DCaveOptions optionsValue = Generators2DClient::CaveOptions::toC(options);
        HaylenProcedural2DGenerators2DGrid result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->generateCave(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "generateCave");
        return Generators2DClient::Grid::fromC(result);
    }

    [[nodiscard]] Generators2DClient::Grid generateWalk(const Generators2DClient::WalkOptions& options) const {
        const HaylenProcedural2DGenerators2DWalkOptions optionsValue = Generators2DClient::WalkOptions::toC(options);
        HaylenProcedural2DGenerators2DGrid result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->generateWalk(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "generateWalk");
        return Generators2DClient::Grid::fromC(result);
    }

    [[nodiscard]] Generators2DClient::Grid generateDungeon(HaylenSink rooms, const Generators2DClient::DungeonOptions& options) const {
        const HaylenProcedural2DGenerators2DDungeonOptions optionsValue = Generators2DClient::DungeonOptions::toC(options);
        HaylenProcedural2DGenerators2DGrid result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->generateDungeon(self, rooms, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "generateDungeon");
        return Generators2DClient::Grid::fromC(result);
    }

    [[nodiscard]] Generators2DClient::Grid generateMaze(const Generators2DClient::MazeOptions& options) const {
        const HaylenProcedural2DGenerators2DMazeOptions optionsValue = Generators2DClient::MazeOptions::toC(options);
        HaylenProcedural2DGenerators2DGrid result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->generateMaze(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "generateMaze");
        return Generators2DClient::Grid::fromC(result);
    }

    [[nodiscard]] Generators2DClient::Grid collapse(const Generators2DClient::Grid& sample, const Generators2DClient::CollapseOptions& options) const {
        const HaylenProcedural2DGenerators2DGrid sampleValue = Generators2DClient::Grid::toC(sample);
        const HaylenProcedural2DGenerators2DCollapseOptions optionsValue = Generators2DClient::CollapseOptions::toC(options);
        HaylenProcedural2DGenerators2DGrid result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->collapse(self, &sampleValue, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "collapse");
        return Generators2DClient::Grid::fromC(result);
    }

    [[nodiscard]] Generators2DClient::Grid autotile(const Generators2DClient::Grid& terrain, const Generators2DClient::AutotileOptions& options) const {
        const HaylenProcedural2DGenerators2DGrid terrainValue = Generators2DClient::Grid::toC(terrain);
        const HaylenProcedural2DGenerators2DAutotileOptions optionsValue = Generators2DClient::AutotileOptions::toC(options);
        HaylenProcedural2DGenerators2DGrid result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->autotile(self, &terrainValue, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "autotile");
        return Generators2DClient::Grid::fromC(result);
    }

  private:
    const HaylenProcedural2DGenerators2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::procedural2d
