#pragma once

#include <array>
#include <compare>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Object2D.hpp"
#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::tiled {

// Applies the automapping rules of Tiled to a map at run time, the way the editor does, so a level painted with plain tiles, or made by code, gets its borders, corners and decorations. A rule map holds `input`, `inputnot` and `output` layers, optionally with an index, the special tiles of the automapping rules tileset by their `MatchType`, a `rule_options` layer and the map properties `DeleteTiles`, `MatchOutsideMap`, `OverflowBorder`, `WrapBorder`, `MatchInOrder` and `NoOverlappingOutput`, and a rules file lists rule maps with filters of map names.
class AutoMapper2D final {
  public:
    // Reads the text of a file of the package by its resolved path.
    using TextReader = std::function<std::string(const std::string& path)>;

    // What one call changed: the ids of the layers it wrote or created, the tilesets it added to the map and how many times rules matched.
    struct Result {
        std::vector<std::uint32_t> layers;
        std::vector<std::uint32_t> objectLayers;
        std::size_t matches = 0;
    };

    // A rule map with the filter of map names that the rules file gave it, empty for every map.
    struct RuleMap {
        std::shared_ptr<Map2D> map;
        std::string filter;
    };

    explicit AutoMapper2D(std::vector<RuleMap> ruleMaps);

    // Loads a rules file, whose lines name rule maps, other rules files and `[filters]`, or one rule map, by its path inside the package content folder. The text of a file tells which of them it is, since a map starts with its bracket. Throws `std::invalid_argument` for rule maps without input or output layers and for rule maps with `regions` layers.
    [[nodiscard]] static AutoMapper2D load(std::string_view path, const TextReader& readText, const Map2D::FileReader& readJson);

    // Tells whether a filter of a rules file, where `*` stands for any text, matches the file name of a map.
    [[nodiscard]] static bool matchesFilter(std::string_view filter, std::string_view mapPath) noexcept;

    [[nodiscard]] const std::vector<RuleMap>& getRuleMaps() const noexcept {
        return ruleMaps;
    }

    // Applies every rule map whose filter matches the map, in order, so later rule maps see what earlier ones wrote. The random generator picks the outputs and the rules with a probability.
    Result apply(Map2D& map, math::Random& random) const;

  private:
    friend class TiledNames2D;

    // The flips and rotation a layer of input ignores when it compares tiles, as gid flag bits.
    static constexpr std::uint32_t kAllFlags = Map2D::kFlagMask;

    // The global id of an input tile whose tileset the map lacks, which no cell holds.
    static constexpr std::uint32_t kMissingTile = 0xFFFFFFFFU;

    enum class Match : std::uint8_t {
        Tile,
        Empty,
        Ignore,
        NonEmpty,
        Other,
        Negate,
    };

    struct Cell {
        int x = 0;
        int y = 0;

        friend auto operator<=>(const Cell&, const Cell&) = default;
    };

    struct Entry {
        Match match = Match::Tile;
        std::uint32_t gid = 0;
        std::uint32_t ignoredFlags = 0;
    };

    // The condition of one target layer for one input index at one cell: the tiles one of which must be there, and the tiles none of which may be.
    struct CellCondition {
        Cell cell;
        std::vector<Entry> wanted{};
        std::vector<Entry> unwanted{};
        bool negated = false;
    };

    struct TargetCondition {
        std::string layer;
        std::vector<CellCondition> cells{};
        std::vector<std::uint32_t> used{};
        bool usesEmpty = false;
    };

    struct InputIndex {
        std::string index;
        std::vector<TargetCondition> targets{};
    };

    struct OutputLayer {
        std::string layer;
        bool objects = false;
        std::vector<std::pair<Cell, Entry>> cells{};
        std::vector<Object2D> placed{};
        Properties2D properties{};
    };

    struct OutputIndex {
        std::string index;
        float probability = 1.0F;
        std::vector<OutputLayer> layers{};
    };

    struct Options {
        int modX = 1;
        int modY = 1;
        int offsetX = 0;
        int offsetY = 0;
        float probability = 1.0F;
        bool disabled = false;
        bool noOverlappingOutput = false;
    };

    struct Rule {
        Cell origin;
        std::vector<Cell> region;
        std::vector<Cell> inputCells;
        std::vector<InputIndex> inputs;
        std::vector<OutputIndex> outputs;
        Options options;

        // Whether empty cells alone meet the rule, so it matches also where an infinite map has no chunks.
        bool matchesEmptiness = false;
    };

    // Cells of a map from the first to the last column and row, both in it.
    struct Area {
        int left = 0;
        int top = 0;
        int right = 0;
        int bottom = 0;
    };

    // Rows where a rule may match, each over the same columns, as pairs of the first and the last one from left to right.
    struct Band {
        int top = 0;
        int bottom = 0;
        std::vector<std::pair<int, int>> columns;
    };

    struct CompiledMap {
        std::shared_ptr<Map2D> source;
        std::string filter;
        std::vector<Rule> rules{};
        bool deleteTiles = false;
        bool matchOutsideMap = false;
        bool overflowBorder = false;
        bool wrapBorder = false;
        bool matchInOrder = false;
    };

    // Cells by row and then by column.
    using CellSet = std::set<std::pair<int, int>>;

    // A layer of a rule map that conditions come from, with the index and the target layer that its name holds.
    struct InputSource {
        const Layer2D* layer = nullptr;
        bool inverted = false;
        std::string index;
        std::string target;
    };

    struct OutputSource {
        const Layer2D* layer = nullptr;
        std::string index;
        std::string target;
    };

    // The layers of a rule map by what their names say, with the layer of options, if the map has one.
    struct Sources {
        std::vector<InputSource> inputs;
        std::vector<OutputSource> outputs;
        const Layer2D* options = nullptr;
    };

    // The working map with its edits counted.
    struct Target;

    static void collectLayers(std::vector<Layer2D>& layers, std::vector<Layer2D*>& found);

    // Whether the text of a file is a map, a document whose first character opens it, rather than the lines of a rules file.
    [[nodiscard]] static bool isMap(std::string_view text) noexcept;
    static void loadRules(std::string_view path, const TextReader& readText, const Map2D::FileReader& readJson, std::string filter, std::vector<RuleMap>& found, int depth);
    [[nodiscard]] static CompiledMap compile(const RuleMap& ruleMap);
    [[nodiscard]] static Sources findSources(Map2D& map);
    static void addFilledCells(const Map2D& map, const Layer2D& layer, CellSet& cells);

    // Takes the first cell out of the set with every cell that touches it or another cell of the region.
    [[nodiscard]] static std::vector<Cell> takeRegion(CellSet& cells);
    static void readInput(const Map2D& map, const InputSource& input, const CellSet& covered, Rule& rule);

    // Tells each condition what the rule uses on its layer, and drops the conditions that hold everywhere.
    static void finishInputs(Rule& rule);

    // Refuses an output that no map could take before a rule writes anything.
    static void requireOutputTile(const Map2D& map, std::uint32_t gid);
    static void readOutput(const Map2D& map, const OutputSource& output, Rule& rule);
    [[nodiscard]] static Options readRuleOptions(const Map2D& map, const Layer2D& layer, const Rule& rule, Options defaults);
    [[nodiscard]] static Match matchOf(const Map2D& map, std::uint32_t gid);
    [[nodiscard]] static math::Vec2 objectCellSize(const Map2D& map) noexcept;
    [[nodiscard]] static Cell objectCell(const Object2D& object, const Map2D& map) noexcept;
    [[nodiscard]] static Options readOptions(const Properties2D& properties, Options defaults);
    [[nodiscard]] static bool matches(const Entry& entry, std::uint32_t gid, const TargetCondition& target) noexcept;
    [[nodiscard]] static bool holds(const CellCondition& cell, std::uint32_t gid, const TargetCondition& target) noexcept;
    [[nodiscard]] static bool satisfies(const CompiledMap& compiled, const Rule& rule, const Target& target, Cell offset);
    [[nodiscard]] static bool matchesEmptiness(const Rule& rule) noexcept;

    // The areas of the chunks of every tile layer of an infinite map, and the box around them, without a value when the map has no chunk.
    [[nodiscard]] static std::vector<Area> findChunks(Map2D& map);
    [[nodiscard]] static std::optional<Area> findBox(const std::vector<Area>& areas) noexcept;
    [[nodiscard]] static std::int64_t countCells(const Area& area) noexcept;

    // Refuses a map whose chunks lie so far apart that a rule for empty cells would fill more cells between them than a map holds.
    void requireFillableBox(Map2D& map) const;

    // The places where a rule of a size touches one of the areas inside a box, row by row, so nothing walks the cells between areas that lie far apart.
    [[nodiscard]] static std::vector<Band> findBands(const std::vector<Area>& areas, const Area& box, Cell size);

    // The places of a rule in the box of a map, row by row, that its options, its probability and its input allow.
    [[nodiscard]] static std::vector<Cell> findMatches(const CompiledMap& compiled, const Rule& rule, const Target& target, const Area& box, math::Random& random);
    [[nodiscard]] static CompiledMap translateInputs(const CompiledMap& compiled, const Target& target);
    void applyMap(const CompiledMap& source, Target& target, math::Random& random) const;
    static void write(const CompiledMap& compiled, const Rule& rule, Target& target, Cell offset, math::Random& random, std::set<std::pair<std::string, Cell>>& written);

    static constexpr int kMaxRulesDepth = 16;

    std::vector<RuleMap> ruleMaps;
    std::vector<CompiledMap> compiled;
};

} // namespace haylen::tiled
