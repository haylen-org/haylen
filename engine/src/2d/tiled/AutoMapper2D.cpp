#include "haylen/2d/tiled/AutoMapper2D.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "2d/tiled/MapParser2D.hpp"
#include "2d/tiled/TiledNames2D.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::tiled {

struct AutoMapper2D::Target {
    Map2D& map;
    Result& result;
    std::uint32_t nextLayerId = 1;
    std::uint32_t nextObjectId = 1;
    std::map<const Tileset2D*, std::uint32_t> firstGids{};

    // The layers by name and kind, found once, until a new layer moves them.
    mutable std::map<std::pair<std::string, Layer2D::Kind>, Layer2D*, std::less<>> layers{};

    // The bottom-most layer of the name and kind, which a rule reads and writes.
    [[nodiscard]] Layer2D* findLayer(std::string_view name, Layer2D::Kind kind) const {
        const auto cached = layers.find(std::pair{std::string(name), kind});
        if (cached != layers.end()) {
            return cached->second;
        }

        std::vector<Layer2D*> all;
        AutoMapper2D::collectLayers(map.layers, all);
        const auto found = std::ranges::find_if(all, [&](const Layer2D* layer) { return layer->name == name && layer->kind == kind; });
        Layer2D* layer = found != all.end() ? *found : nullptr;
        layers.emplace(std::pair{std::string(name), kind}, layer);
        return layer;
    }

    // A missing output layer joins on top of the map, as large as a finite map.
    [[nodiscard]] Layer2D& requireLayer(std::string_view name, Layer2D::Kind kind) {
        if (Layer2D* layer = findLayer(name, kind)) {
            return *layer;
        }

        Layer2D created{.id = nextLayerId++, .name = std::string(name), .kind = kind};
        created.infinite = kind == Layer2D::Kind::Tile && map.infinite;
        if (kind == Layer2D::Kind::Tile && !map.infinite) {
            created.width = map.width;
            created.height = map.height;
            created.gids.assign(static_cast<std::size_t>(map.width) * static_cast<std::size_t>(map.height), 0U);
        }

        map.layers.push_back(std::move(created));
        layers.clear();
        return map.layers.back();
    }

    // Cells outside a finite map are empty, unless its border repeats the cells along the edge or wraps around to the other side.
    [[nodiscard]] std::uint32_t getGid(const CompiledMap& rules, const Layer2D* layer, Cell cell) const {
        if (layer == nullptr) {
            return 0;
        }

        if (!map.infinite && (cell.x < 0 || cell.y < 0 || cell.x >= map.width || cell.y >= map.height)) {
            if (rules.wrapBorder) {
                cell = {((cell.x % map.width) + map.width) % map.width, ((cell.y % map.height) + map.height) % map.height};
            } else if (rules.overflowBorder) {
                cell = {std::clamp(cell.x, 0, map.width - 1), std::clamp(cell.y, 0, map.height - 1)};
            } else {
                return 0;
            }
        }

        return layer->getGid(cell.x, cell.y);
    }

    // A finite map keeps its size, and an infinite one grows a chunk of 16 cells around a cell it lacks that takes a tile.
    void setGid(Layer2D& layer, Cell cell, std::uint32_t gid) {
        if (!map.infinite) {
            if (cell.x >= 0 && cell.y >= 0 && cell.x < layer.width && cell.y < layer.height) {
                layer.setGid(cell.x, cell.y, gid);
            }

            return;
        }

        if (!layer.contains(cell.x, cell.y)) {
            if (gid == 0) {
                return;
            }

            constexpr int kChunk = 16;
            const int left = cell.x >= 0 ? cell.x / kChunk * kChunk : (cell.x - kChunk + 1) / kChunk * kChunk;
            const int top = cell.y >= 0 ? cell.y / kChunk * kChunk : (cell.y - kChunk + 1) / kChunk * kChunk;
            layer.chunks.push_back({.x = left, .y = top, .width = kChunk, .height = kChunk, .gids = std::vector<std::uint32_t>(kChunk * kChunk, 0U)});
        }

        layer.setGid(cell.x, cell.y, gid);
    }

    // The first global id of a tileset of a rule map in the map, when the map holds the same tileset, by its file or by its name, image and size.
    [[nodiscard]] std::optional<std::uint32_t> findFirstGid(const Tileset2D* tileset) const {
        if (const auto known = firstGids.find(tileset); known != firstGids.end()) {
            return known->second;
        }

        // clang-format off
        const auto same = std::ranges::find_if(map.tilesets, [tileset](const Map2D::TilesetReference& candidate) {
            const Tileset2D& other = *candidate.tileset;
            return !tileset->path.empty() ? other.path == tileset->path : other.name == tileset->name && other.image == tileset->image && other.tileCount == tileset->tileCount;
        });
        // clang-format on
        return same != map.tilesets.end() ? std::optional(same->firstGid) : std::nullopt;
    }

    // A tile of the input of a rule map takes the global id of its tileset in the map, and a tile of a tileset the map lacks matches nothing there.
    [[nodiscard]] std::uint32_t lookup(const Map2D& rules, std::uint32_t gid) const {
        const Map2D::TilesetReference* reference = rules.findTileset(gid);
        const std::optional<std::uint32_t> firstGid = reference != nullptr ? findFirstGid(reference->tileset.get()) : std::nullopt;
        return firstGid ? (*firstGid + (Map2D::tileId(gid) - reference->firstGid)) | (gid & Map2D::kFlagMask) : kMissingTile;
    }

    // A tile of the output of a rule map, whose tileset was checked as the rules compiled, takes the global id of its tileset in the map, which joins the map when the map lacks it.
    [[nodiscard]] std::uint32_t translate(const Map2D& rules, std::uint32_t gid) {
        const Map2D::TilesetReference* reference = rules.findTileset(gid);
        const Tileset2D* tileset = reference->tileset.get();
        auto found = firstGids.find(tileset);
        if (found == firstGids.end()) {
            std::uint32_t firstGid = 0;
            if (const std::optional<std::uint32_t> same = findFirstGid(tileset)) {
                firstGid = *same;
            } else {
                firstGid = map.getNextFirstGid();
                map.tilesets.push_back({.firstGid = firstGid, .tileset = reference->tileset});
            }

            found = firstGids.emplace(tileset, firstGid).first;
        }

        return (found->second + (Map2D::tileId(gid) - reference->firstGid)) | (gid & Map2D::kFlagMask);
    }

    void markLayer(const Layer2D& layer) {
        std::vector<std::uint32_t>& list = layer.kind == Layer2D::Kind::Object ? result.objectLayers : result.layers;
        if (std::ranges::find(list, layer.id) == list.end()) {
            list.push_back(layer.id);
        }
    }
};

void AutoMapper2D::collectLayers(std::vector<Layer2D>& layers, std::vector<Layer2D*>& found) {
    for (Layer2D& layer : layers) {
        if (layer.kind == Layer2D::Kind::Group) {
            collectLayers(layer.layers, found);
        } else {
            found.push_back(&layer);
        }
    }
}

AutoMapper2D::AutoMapper2D(std::vector<RuleMap> maps) : ruleMaps(std::move(maps)) {
    for (const RuleMap& ruleMap : ruleMaps) {
        compiled.push_back(compile(ruleMap));
    }
}

AutoMapper2D AutoMapper2D::load(std::string_view path, const TextReader& readText, const Map2D::FileReader& readJson) {
    std::vector<RuleMap> found;
    loadRules(path, readText, readJson, {}, found, 0);
    return AutoMapper2D(std::move(found));
}

bool AutoMapper2D::isMap(std::string_view text) noexcept {
    const std::size_t first = text.find_first_not_of(" \t\r\n");
    return first != std::string_view::npos && (text[first] == '{' || text[first] == '<');
}

// A rules file lists rule maps and other rules files relative to itself, a line in square brackets filters the map names of the lines after it, and lines that start with "#" or "//" are comments.
void AutoMapper2D::loadRules(std::string_view path, const TextReader& readText, const Map2D::FileReader& readJson, std::string filter, std::vector<RuleMap>& found, int depth) {
    if (depth > kMaxRulesDepth) {
        throw std::invalid_argument("The automapping rules file \"" + std::string(path) + "\" includes itself.");
    }

    const std::string file = io::Path::normalizeAsset(path);
    const std::string text = readText(file);
    if (isMap(text)) {
        found.push_back({.map = std::make_shared<Map2D>(Map2D::parse(readJson(file), file, readJson)), .filter = std::move(filter)});
        return;
    }

    const std::string directory{io::Path::directory(file)};
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos) {
            continue;
        }

        line = line.substr(first, line.find_last_not_of(" \t\r") - first + 1);
        if (line.starts_with('#') || line.starts_with("//")) {
            continue;
        }

        if (line.starts_with('[') && line.ends_with(']')) {
            filter = line.substr(1, line.size() - 2);
            continue;
        }

        loadRules(MapParser2D::resolve(directory, line), readText, readJson, filter, found, depth + 1);
    }
}

bool AutoMapper2D::matchesFilter(std::string_view filter, std::string_view mapPath) noexcept {
    const std::string_view name = mapPath.substr(mapPath.find_last_of('/') == std::string_view::npos ? 0 : mapPath.find_last_of('/') + 1);
    // A star matches any text, so the name is matched piece by piece between the stars, from the left.
    std::size_t position = 0;
    std::size_t start = 0;
    bool anchored = true;
    while (start <= filter.size()) {
        const std::size_t star = filter.find('*', start);
        const std::string_view piece = filter.substr(start, star == std::string_view::npos ? std::string_view::npos : star - start);
        if (star == std::string_view::npos) {
            return anchored ? name.substr(position) == piece : name.size() >= position + piece.size() && name.ends_with(piece);
        }

        if (anchored) {
            if (name.substr(position, piece.size()) != piece) {
                return false;
            }

            position += piece.size();
        } else {
            const std::size_t at = name.find(piece, position);
            if (at == std::string_view::npos) {
                return false;
            }

            position = at + piece.size();
        }

        anchored = false;
        start = star + 1;
    }

    return true;
}

// The objects of an isometric map measure both sides of a cell in the height of a tile.
math::Vec2 AutoMapper2D::objectCellSize(const Map2D& map) noexcept {
    return map.orientation == Map2D::Orientation::Isometric ? math::Vec2{map.tileSize.y, map.tileSize.y} : map.tileSize;
}

// A tile object stands on its origin at its bottom edge, which on an isometric map is the bottom corner of its cell, so it lies in the cell above its origin, while other objects lie in the cell of their origin.
AutoMapper2D::Cell AutoMapper2D::objectCell(const Object2D& object, const Map2D& map) noexcept {
    const math::Vec2 size = objectCellSize(map);
    math::Vec2 cell = object.position / size;
    if (object.gid != 0) {
        cell -= map.orientation == Map2D::Orientation::Isometric ? math::Vec2{0.5F, 0.5F} : math::Vec2{0.0F, 0.5F};
    }

    return {static_cast<int>(std::floor(cell.x)), static_cast<int>(std::floor(cell.y))};
}

AutoMapper2D::Match AutoMapper2D::matchOf(const Map2D& map, std::uint32_t gid) {
    const Map2D::TilesetReference* reference = map.findTileset(gid);
    const Tile2D* tile = reference != nullptr ? reference->tileset->findTile(Map2D::tileId(gid) - reference->firstGid) : nullptr;
    if (tile == nullptr || !tile->properties.has("MatchType")) {
        return Match::Tile;
    }

    const std::string type = tile->properties.getString("MatchType", "");
    const std::optional<Match> match = TiledNames2D::MatchTypes::fromName(type);
    if (match) {
        return *match;
    }

    throw std::invalid_argument("The automapping tile type \"" + type + "\" is unknown. It is \"Empty\", \"Ignore\", \"NonEmpty\", \"Other\" or \"Negate\".");
}

AutoMapper2D::Options AutoMapper2D::readOptions(const Properties2D& properties, Options defaults) {
    defaults.modX = std::max(1, static_cast<int>(properties.getNumber("ModX", defaults.modX)));
    defaults.modY = std::max(1, static_cast<int>(properties.getNumber("ModY", defaults.modY)));
    defaults.offsetX = static_cast<int>(properties.getNumber("OffsetX", defaults.offsetX));
    defaults.offsetY = static_cast<int>(properties.getNumber("OffsetY", defaults.offsetY));
    defaults.probability = static_cast<float>(properties.getNumber("Probability", defaults.probability));
    defaults.disabled = properties.getBool("Disabled", defaults.disabled);
    defaults.noOverlappingOutput = properties.getBool("NoOverlappingOutput", defaults.noOverlappingOutput);
    return defaults;
}

AutoMapper2D::Sources AutoMapper2D::findSources(Map2D& map) {
    Sources sources;
    std::vector<Layer2D*> layers;
    collectLayers(map.layers, layers);

    for (const Layer2D* layer : layers) {
        std::string lower = layer->name;
        std::ranges::transform(lower, lower.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
        const std::size_t underscore = layer->name.find('_');

        if (lower == "regions" || lower.starts_with("regions_")) {
            throw std::invalid_argument("The rule map \"" + map.path + "\" has \"regions\" layers, which rule maps do not take. Remove them, so its rules follow the tiles of their input and output layers.");
        }

        if (lower == "rule_options") {
            sources.options = layer;
        } else if (lower.starts_with("input") && underscore != std::string::npos && layer->kind == Layer2D::Kind::Tile) {
            std::string index = lower.substr(5, underscore - 5);
            const bool inverted = index.starts_with("not");
            sources.inputs.push_back({.layer = layer, .inverted = inverted, .index = inverted ? index.substr(3) : index, .target = layer->name.substr(underscore + 1)});
        } else if (lower.starts_with("output") && underscore != std::string::npos && layer->kind != Layer2D::Kind::Image) {
            sources.outputs.push_back({.layer = layer, .index = lower.substr(6, underscore - 6), .target = layer->name.substr(underscore + 1)});
        }
    }

    if (sources.inputs.empty() || sources.outputs.empty()) {
        throw std::invalid_argument("The rule map \"" + map.path + "\" needs an input layer and an output layer.");
    }

    return sources;
}

void AutoMapper2D::addFilledCells(const Map2D& map, const Layer2D& layer, CellSet& cells) {
    // clang-format off
    const auto addArea = [&](int left, int top, int width, int height) {
        for (int row = top; row < top + height; ++row) {
            for (int column = left; column < left + width; ++column) {
                if (layer.getGid(column, row) != 0) {
                    cells.insert({row, column});
                }
            }
        }
    };
    // clang-format on
    if (!map.infinite) {
        addArea(0, 0, map.width, map.height);
    }

    for (const Layer2D::Chunk& chunk : layer.chunks) {
        addArea(chunk.x, chunk.y, chunk.width, chunk.height);
    }
}

// The cells come out row by row from the top.
std::vector<AutoMapper2D::Cell> AutoMapper2D::takeRegion(CellSet& cells) {
    std::vector<Cell> region;
    std::vector<std::pair<int, int>> pending{*cells.begin()};
    cells.erase(cells.begin());
    while (!pending.empty()) {
        const auto [row, column] = pending.back();
        pending.pop_back();
        region.push_back({column, row});

        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (const auto next = cells.find({row + dy, column + dx}); next != cells.end()) {
                    pending.push_back(*next);
                    cells.erase(next);
                }
            }
        }
    }

    std::ranges::sort(region, [](Cell a, Cell b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    return region;
}

// Conditions read the cells of the rule relative to its origin.
void AutoMapper2D::readInput(const Map2D& map, const InputSource& input, const CellSet& covered, Rule& rule) {
    auto index = std::ranges::find(rule.inputs, input.index, &InputIndex::index);
    if (index == rule.inputs.end()) {
        rule.inputs.push_back({.index = input.index});
        index = rule.inputs.end() - 1;
    }

    auto target = std::ranges::find(index->targets, input.target, &TargetCondition::layer);
    if (target == index->targets.end()) {
        index->targets.push_back({.layer = input.target});
        target = index->targets.end() - 1;
    }

    const std::uint32_t ignored = (input.layer->properties.getBool("IgnoreHorizontalFlip", false) ? Map2D::kFlipHorizontal : 0U) | (input.layer->properties.getBool("IgnoreVerticalFlip", false) ? Map2D::kFlipVertical : 0U) | (input.layer->properties.getBool("IgnoreDiagonalFlip", false) ? Map2D::kFlipDiagonal : 0U) | (input.layer->properties.getBool("IgnoreHexRotate120", false) ? Map2D::kRotateHexagonal : 0U);
    const bool strictEmpty = input.layer->properties.getBool("AutoEmpty", false) || input.layer->properties.getBool("StrictEmpty", false);
    for (const Cell cell : rule.region) {
        const std::uint32_t gid = input.layer->getGid(cell.x, cell.y);
        const Cell relative{cell.x - rule.origin.x, cell.y - rule.origin.y};
        auto condition = std::ranges::find(target->cells, relative, &CellCondition::cell);
        if (condition == target->cells.end()) {
            target->cells.push_back({.cell = relative});
            condition = target->cells.end() - 1;
        }

        if (gid == 0) {
            if (strictEmpty && covered.contains({cell.y, cell.x}) && !input.inverted) {
                condition->wanted.push_back({.match = Match::Empty});
            }

            continue;
        }

        const Match match = matchOf(map, gid);
        if (match == Match::Negate) {
            condition->negated = true;
        } else if (match != Match::Ignore) {
            (input.inverted ? condition->unwanted : condition->wanted).push_back({.match = match, .gid = gid, .ignoredFlags = ignored});
        }
    }
}

void AutoMapper2D::finishInputs(Rule& rule) {
    // The tiles a rule uses on a target layer are what "Other" stays away from, over every index of the rule.
    std::map<std::string, std::pair<std::vector<std::uint32_t>, bool>> used;
    for (const InputIndex& index : rule.inputs) {
        for (const TargetCondition& target : index.targets) {
            for (const CellCondition& condition : target.cells) {
                for (const std::vector<Entry>* entries : {&condition.wanted, &condition.unwanted}) {
                    for (const Entry& entry : *entries) {
                        if (entry.match == Match::Tile) {
                            used[target.layer].first.push_back(Map2D::tileId(entry.gid));
                        } else if (entry.match == Match::Empty) {
                            used[target.layer].second = true;
                        }
                    }
                }
            }
        }
    }

    // An input layer without tiles in the rule sets no condition, and an index without conditions is no alternative, since it would hold everywhere.
    for (InputIndex& index : rule.inputs) {
        for (TargetCondition& target : index.targets) {
            std::erase_if(target.cells, [](const CellCondition& condition) { return condition.wanted.empty() && condition.unwanted.empty(); });
            target.used = used[target.layer].first;
            target.usesEmpty = used[target.layer].second;
        }

        std::erase_if(index.targets, [](const TargetCondition& target) { return target.cells.empty(); });
    }

    std::erase_if(rule.inputs, [](const InputIndex& index) { return index.targets.empty(); });
}

void AutoMapper2D::requireOutputTile(const Map2D& map, std::uint32_t gid) {
    if (map.findTileset(gid) == nullptr) {
        throw std::invalid_argument("A rule map outputs the tile \"" + std::to_string(Map2D::tileId(gid)) + "\", which no tileset of the rule map holds.");
    }
}

// An output index with nothing in the rule is never chosen, and the top layer of an index sets its probability.
void AutoMapper2D::readOutput(const Map2D& map, const OutputSource& output, Rule& rule) {
    OutputLayer written{.layer = output.target, .objects = output.layer->kind == Layer2D::Kind::Object};
    std::vector<Property2D> kept;
    for (const Property2D& property : output.layer->properties.getItems()) {
        if (property.name != "Probability") {
            kept.push_back(property);
        }
    }

    written.properties = Properties2D(std::move(kept));
    for (const Cell cell : rule.region) {
        if (output.layer->kind == Layer2D::Kind::Tile) {
            if (const std::uint32_t gid = output.layer->getGid(cell.x, cell.y); gid != 0) {
                requireOutputTile(map, gid);
                written.cells.push_back({{cell.x - rule.origin.x, cell.y - rule.origin.y}, {.match = matchOf(map, gid), .gid = gid}});
            }
        }
    }

    for (const Object2D& object : output.layer->objects) {
        if (std::ranges::find(rule.region, objectCell(object, map)) != rule.region.end()) {
            if (object.gid != 0) {
                requireOutputTile(map, object.gid);
            }

            Object2D placed = object;
            placed.position -= math::Vec2{static_cast<float>(rule.origin.x), static_cast<float>(rule.origin.y)} * objectCellSize(map);
            written.placed.push_back(std::move(placed));
        }
    }

    if (written.cells.empty() && written.placed.empty()) {
        return;
    }

    auto index = std::ranges::find(rule.outputs, output.index, &OutputIndex::index);
    if (index == rule.outputs.end()) {
        rule.outputs.push_back({.index = output.index});
        index = rule.outputs.end() - 1;
    }

    index->probability = static_cast<float>(output.layer->properties.getNumber("Probability", index->probability));
    index->layers.push_back(std::move(written));
}

// The options of a rule come from the map and from every object of the options layer that holds the whole rule.
AutoMapper2D::Options AutoMapper2D::readRuleOptions(const Map2D& map, const Layer2D& layer, const Rule& rule, Options defaults) {
    for (const Object2D& object : layer.objects) {
        const math::Vec2 size = objectCellSize(map);
        const math::Rect2D area{object.position.x / size.x, object.position.y / size.y, object.size.x / size.x, object.size.y / size.y};
        const bool holds = std::ranges::all_of(rule.region, [&area](Cell cell) { return area.contains(math::Rect2D{static_cast<float>(cell.x), static_cast<float>(cell.y), 1.0F, 1.0F}); });
        if (holds) {
            defaults = readOptions(object.properties, defaults);
        }
    }

    return defaults;
}

// A rule is a group of cells that touch, on any side or corner, and hold a tile of an input or output layer, or the origin of an output object.
AutoMapper2D::CompiledMap AutoMapper2D::compile(const RuleMap& ruleMap) {
    Map2D& map = *ruleMap.map;
    CompiledMap result{.source = ruleMap.map, .filter = ruleMap.filter};
    result.deleteTiles = map.properties.getBool("DeleteTiles", false);
    result.overflowBorder = map.properties.getBool("OverflowBorder", false);
    result.wrapBorder = map.properties.getBool("WrapBorder", false);
    result.matchOutsideMap = map.properties.getBool("MatchOutsideMap", map.infinite) || result.overflowBorder || result.wrapBorder;
    result.matchInOrder = map.properties.getBool("MatchInOrder", false);
    const Options defaults = readOptions(map.properties, {});
    const Sources sources = findSources(map);

    // The cells that input tiles cover, which deleting tiles clears, and the cells of every rule.
    CellSet covered;
    for (const InputSource& input : sources.inputs) {
        addFilledCells(map, *input.layer, covered);
    }

    CellSet left = covered;
    for (const OutputSource& output : sources.outputs) {
        if (output.layer->kind == Layer2D::Kind::Tile) {
            addFilledCells(map, *output.layer, left);
        }

        for (const Object2D& object : output.layer->objects) {
            const Cell cell = objectCell(object, map);
            left.insert({cell.y, cell.x});
        }
    }

    while (!left.empty()) {
        Rule rule;
        rule.region = takeRegion(left);
        rule.origin = {std::ranges::min(rule.region, {}, &Cell::x).x, std::ranges::min(rule.region, {}, &Cell::y).y};

        for (const InputSource& input : sources.inputs) {
            readInput(map, input, covered, rule);
        }

        finishInputs(rule);
        rule.matchesEmptiness = matchesEmptiness(rule);
        for (const OutputSource& output : sources.outputs) {
            readOutput(map, output, rule);
        }

        rule.options = sources.options != nullptr ? readRuleOptions(map, *sources.options, rule, defaults) : defaults;
        for (const Cell cell : rule.region) {
            if (covered.contains({cell.y, cell.x})) {
                rule.inputCells.push_back({cell.x - rule.origin.x, cell.y - rule.origin.y});
            }
        }

        for (Cell& cell : rule.region) {
            cell = {cell.x - rule.origin.x, cell.y - rule.origin.y};
        }

        result.rules.push_back(std::move(rule));
    }

    std::ranges::sort(result.rules, [](const Rule& a, const Rule& b) { return a.origin.y != b.origin.y ? a.origin.y < b.origin.y : a.origin.x < b.origin.x; });
    return result;
}

bool AutoMapper2D::matches(const Entry& entry, std::uint32_t gid, const TargetCondition& target) noexcept {
    switch (entry.match) {
    case Match::Tile:
        return gid != 0 && (gid & ~entry.ignoredFlags) == (entry.gid & ~entry.ignoredFlags);
    case Match::Empty:
        return gid == 0;
    case Match::NonEmpty:
        return gid != 0;
    case Match::Other:
        return gid == 0 ? !target.usesEmpty : std::ranges::find(target.used, Map2D::tileId(gid)) == target.used.end();
    case Match::Ignore:
    case Match::Negate:
        break;
    }

    return true;
}

bool AutoMapper2D::holds(const CellCondition& cell, std::uint32_t gid, const TargetCondition& target) noexcept {
    const std::vector<Entry>& wanted = cell.negated ? cell.unwanted : cell.wanted;
    const std::vector<Entry>& unwanted = cell.negated ? cell.wanted : cell.unwanted;
    // clang-format off
    const auto matched = [gid, &target](const Entry& entry) { return matches(entry, gid, target); };
    // clang-format on
    return (wanted.empty() || std::ranges::any_of(wanted, matched)) && std::ranges::none_of(unwanted, matched);
}

bool AutoMapper2D::matchesEmptiness(const Rule& rule) noexcept {
    // clang-format off
    return std::ranges::any_of(rule.inputs, [](const InputIndex& index) {
        return std::ranges::all_of(index.targets, [](const TargetCondition& target) {
            return std::ranges::all_of(target.cells, [&target](const CellCondition& cell) { return holds(cell, 0, target); });
        });
    });
    // clang-format on
}

// A rule matches where every target layer of any one of its input indexes holds one of the wanted tiles and none of the unwanted ones at each of its cells, with the roles swapped at a negated cell.
bool AutoMapper2D::satisfies(const CompiledMap& compiled, const Rule& rule, const Target& target, Cell offset) {
    for (const InputIndex& index : rule.inputs) {
        // clang-format off
        const bool all = std::ranges::all_of(index.targets, [&](const TargetCondition& condition) {
            const Layer2D* layer = target.findLayer(condition.layer, Layer2D::Kind::Tile);
            return std::ranges::all_of(condition.cells, [&](const CellCondition& cell) {
                return holds(cell, target.getGid(compiled, layer, {offset.x + cell.cell.x, offset.y + cell.cell.y}), condition);
            });
        });
        // clang-format on
        if (all) {
            return true;
        }
    }

    return false;
}

std::vector<AutoMapper2D::Area> AutoMapper2D::findChunks(Map2D& map) {
    std::vector<Layer2D*> layers;
    collectLayers(map.layers, layers);
    std::vector<Area> areas;
    for (const Layer2D* layer : layers) {
        for (const Layer2D::Chunk& chunk : layer->chunks) {
            if (chunk.width > 0 && chunk.height > 0) {
                areas.push_back({.left = chunk.x, .top = chunk.y, .right = chunk.x + chunk.width - 1, .bottom = chunk.y + chunk.height - 1});
            }
        }
    }

    return areas;
}

std::optional<AutoMapper2D::Area> AutoMapper2D::findBox(const std::vector<Area>& areas) noexcept {
    if (areas.empty()) {
        return std::nullopt;
    }

    Area box = areas.front();
    for (const Area& area : areas) {
        box = {.left = std::min(box.left, area.left), .top = std::min(box.top, area.top), .right = std::max(box.right, area.right), .bottom = std::max(box.bottom, area.bottom)};
    }

    return box;
}

std::int64_t AutoMapper2D::countCells(const Area& area) noexcept {
    return (static_cast<std::int64_t>(area.right) - area.left + 1) * (static_cast<std::int64_t>(area.bottom) - area.top + 1);
}

void AutoMapper2D::requireFillableBox(Map2D& map) const {
    const std::optional<Area> box = map.infinite ? findBox(findChunks(map)) : std::nullopt;
    if (!box || countCells(*box) <= Map2D::kMaxCells) {
        return;
    }

    for (const CompiledMap& rules : compiled) {
        const bool applies = rules.filter.empty() || matchesFilter(rules.filter, map.path);
        if (applies && std::ranges::any_of(rules.rules, [](const Rule& rule) { return rule.matchesEmptiness && !rule.options.disabled; })) {
            throw std::invalid_argument("The rule map \"" + rules.source->path + "\" has a rule that matches empty cells alone, and the chunks of the infinite map lie too far apart to fill the cells between them. Remove the chunks far away or let the rule need a tile.");
        }
    }
}

std::vector<AutoMapper2D::Band> AutoMapper2D::findBands(const std::vector<Area>& areas, const Area& box, Cell size) {
    std::vector<Area> places;
    std::set<int> edges;
    for (const Area& area : areas) {
        const Area inside{.left = std::max(area.left, box.left), .top = std::max(area.top, box.top), .right = std::min(area.right, box.right), .bottom = std::min(area.bottom, box.bottom)};
        if (inside.left <= inside.right && inside.top <= inside.bottom) {
            places.push_back({.left = inside.left - size.x, .top = inside.top - size.y, .right = inside.right, .bottom = inside.bottom});
            edges.insert({inside.top - size.y, inside.bottom + 1});
        }
    }

    // The columns change only where a place starts or ends, and the places of one band join where they overlap or touch, so no place comes twice.
    std::ranges::sort(places, {}, &Area::left);
    std::vector<Band> bands;
    for (auto edge = edges.begin(); edge != edges.end() && std::next(edge) != edges.end(); ++edge) {
        Band band{.top = *edge, .bottom = *std::next(edge) - 1, .columns = {}};
        for (const Area& place : places) {
            if (place.top > band.top || place.bottom < band.top) {
                continue;
            }

            if (!band.columns.empty() && place.left <= band.columns.back().second + 1) {
                band.columns.back().second = std::max(band.columns.back().second, place.right);
            } else {
                band.columns.emplace_back(place.left, place.right);
            }
        }

        bands.push_back(std::move(band));
    }

    return bands;
}

AutoMapper2D::Result AutoMapper2D::apply(Map2D& map, math::Random& random) const {
    requireFillableBox(map);
    Result result;
    Target target{.map = map, .result = result};
    std::vector<Layer2D*> layers;
    collectLayers(map.layers, layers);
    // clang-format off
    const auto highestLayer = [](const std::vector<Layer2D>& list, const auto& self) -> std::uint32_t {
        std::uint32_t highest = 0;
        for (const Layer2D& layer : list) {
            highest = std::max({highest, layer.id, self(layer.layers, self)});
        }

        return highest;
    };
    // clang-format on
    target.nextLayerId = highestLayer(map.layers, highestLayer) + 1;
    const std::uint32_t firstCreatedLayer = target.nextLayerId;
    for (const Layer2D* layer : layers) {
        for (const Object2D& object : layer->objects) {
            target.nextObjectId = std::max(target.nextObjectId, object.id + 1);
        }
    }

    for (const CompiledMap& rules : compiled) {
        if (rules.filter.empty() || matchesFilter(rules.filter, map.path)) {
            applyMap(rules, target, random);
        }
    }

    // What follows the map takes the layers the rules created and the object layers they wrote as a whole, and the tile layers they wrote over their whole area, besides one whose chunks lie too far apart to walk the cells between them.
    for (const std::uint32_t id : result.layers) {
        if (id >= firstCreatedLayer) {
            map.recordChange(Map2D::Change::Kind::Layer, id);
            continue;
        }

        const Layer2D* layer = map.findLayerById(id);
        Area area{.right = layer->width - 1, .bottom = layer->height - 1};
        for (const Layer2D::Chunk& chunk : layer->chunks) {
            area = {.left = std::min(area.left, chunk.x), .top = std::min(area.top, chunk.y), .right = std::max(area.right, chunk.x + chunk.width - 1), .bottom = std::max(area.bottom, chunk.y + chunk.height - 1)};
        }

        if (countCells(area) > Map2D::kMaxCells) {
            map.recordChange(Map2D::Change::Kind::Layer, id);
        } else {
            map.recordChange(Map2D::Change::Kind::Cells, id, area.left, area.top, area.right - area.left + 1, area.bottom - area.top + 1);
        }
    }

    for (const std::uint32_t id : result.objectLayers) {
        map.recordChange(Map2D::Change::Kind::Layer, id);
    }

    return result;
}

std::vector<AutoMapper2D::Cell> AutoMapper2D::findMatches(const CompiledMap& compiled, const Rule& rule, const Target& target, const Area& box, math::Random& random) {
    std::vector<Cell> found;
    if (rule.options.disabled) {
        return found;
    }

    // Only a rule that empty cells meet matches between the chunks of an infinite map.
    const Cell size{std::ranges::max(rule.region, {}, &Cell::x).x, std::ranges::max(rule.region, {}, &Cell::y).y};
    std::vector<Band> bands;
    if (target.map.infinite) {
        bands = findBands(rule.matchesEmptiness ? std::vector{box} : findChunks(target.map), box, size);
    } else if (compiled.matchOutsideMap) {
        bands = findBands({box}, box, size);
    } else {
        bands.push_back({.top = box.top, .bottom = box.bottom - size.y, .columns = {{box.left, box.right - size.x}}});
    }

    for (const Band& band : bands) {
        for (int y = band.top; y <= band.bottom; ++y) {
            for (const auto& [first, last] : band.columns) {
                for (int x = first; x <= last; ++x) {
                    const bool placed = ((x - rule.options.offsetX) % rule.options.modX + rule.options.modX) % rule.options.modX == 0 && ((y - rule.options.offsetY) % rule.options.modY + rule.options.modY) % rule.options.modY == 0;
                    if (placed && satisfies(compiled, rule, target, {x, y}) && (rule.options.probability >= 1.0F || random.nextFloat() < rule.options.probability)) {
                        found.push_back({x, y});
                    }
                }
            }
        }
    }

    return found;
}

// Rules match against the map as it was before the rule map and then write in order, or match and write one by one in order when the rule map matches in order. Finite maps place rules inside themselves unless they match outside, and infinite maps place them in the box around their chunks.
void AutoMapper2D::applyMap(const CompiledMap& source, Target& target, math::Random& random) const {
    Map2D& map = target.map;
    const CompiledMap rules = translateInputs(source, target);
    const std::optional<Area> box = map.infinite ? findBox(findChunks(map)) : Area{.right = map.width - 1, .bottom = map.height - 1};
    if (!box) {
        return;
    }

    if (rules.matchInOrder) {
        for (std::size_t index = 0; index < rules.rules.size(); ++index) {
            std::set<std::pair<std::string, Cell>> written;
            for (const Cell offset : findMatches(rules, rules.rules[index], target, *box, random)) {
                if (satisfies(rules, rules.rules[index], target, offset)) {
                    write(source, source.rules[index], target, offset, random, written);
                }
            }
        }

        return;
    }

    std::vector<std::vector<Cell>> matches;
    matches.reserve(rules.rules.size());
    for (const Rule& rule : rules.rules) {
        matches.push_back(findMatches(rules, rule, target, *box, random));
    }

    for (std::size_t index = 0; index < rules.rules.size(); ++index) {
        std::set<std::pair<std::string, Cell>> written;
        for (const Cell offset : matches[index]) {
            write(source, source.rules[index], target, offset, random, written);
        }
    }
}

// The input tiles of a rule map name tiles by its own tilesets, so they take the global ids of the same tilesets in the map before they match.
AutoMapper2D::CompiledMap AutoMapper2D::translateInputs(const CompiledMap& compiled, const Target& target) {
    CompiledMap translated = compiled;
    for (Rule& rule : translated.rules) {
        for (InputIndex& index : rule.inputs) {
            for (TargetCondition& condition : index.targets) {
                for (CellCondition& cell : condition.cells) {
                    for (std::vector<Entry>* entries : {&cell.wanted, &cell.unwanted}) {
                        for (Entry& entry : *entries) {
                            if (entry.match == Match::Tile) {
                                entry.gid = target.lookup(*compiled.source, entry.gid);
                            }
                        }
                    }
                }

                for (std::uint32_t& used : condition.used) {
                    used = Map2D::tileId(target.lookup(*compiled.source, used));
                }
            }
        }
    }

    return translated;
}

// One indexed output is picked by the weight of its probability, and the outputs without an index always write. A rule that keeps its outputs apart skips a match that would write over a cell it already wrote.
void AutoMapper2D::write(const CompiledMap& rules, const Rule& rule, Target& target, Cell offset, math::Random& random, std::set<std::pair<std::string, Cell>>& written) {
    std::vector<const OutputIndex*> chosen;
    float total = 0.0F;
    for (const OutputIndex& output : rule.outputs) {
        if (output.index.empty()) {
            chosen.push_back(&output);
        } else {
            total += std::max(output.probability, 0.0F);
        }
    }

    if (total > 0.0F) {
        float pick = random.nextFloat() * total;
        for (const OutputIndex& output : rule.outputs) {
            if (!output.index.empty() && output.probability > 0.0F) {
                pick -= output.probability;
                if (pick < 0.0F) {
                    chosen.push_back(&output);
                    break;
                }
            }
        }
    }

    if (rule.options.noOverlappingOutput) {
        std::set<std::pair<std::string, Cell>> cells;
        for (const OutputIndex* output : chosen) {
            for (const OutputLayer& layer : output->layers) {
                for (const auto& [cell, entry] : layer.cells) {
                    if (entry.match == Match::Tile || entry.match == Match::Empty) {
                        cells.insert({layer.layer, {offset.x + cell.x, offset.y + cell.y}});
                    }
                }
            }
        }

        if (std::ranges::any_of(cells, [&written](const auto& cell) { return written.contains(cell); })) {
            return;
        }

        written.merge(cells);
    }

    ++target.result.matches;

    const Map2D& source = *rules.source;
    const math::Vec2 shift = math::Vec2{static_cast<float>(offset.x), static_cast<float>(offset.y)} * objectCellSize(target.map);

    if (rules.deleteTiles) {
        for (const OutputIndex& output : rule.outputs) {
            for (const OutputLayer& layer : output.layers) {
                Layer2D& cleared = target.requireLayer(layer.layer, layer.objects ? Layer2D::Kind::Object : Layer2D::Kind::Tile);
                for (const Cell cell : rule.inputCells) {
                    const Cell at{offset.x + cell.x, offset.y + cell.y};
                    if (layer.objects) {
                        std::erase_if(cleared.objects, [&](const Object2D& object) { return objectCell(object, target.map) == at; });
                    } else {
                        target.setGid(cleared, at, 0);
                    }
                }

                target.markLayer(cleared);
            }
        }
    }

    for (const OutputIndex* output : chosen) {
        for (const OutputLayer& layer : output->layers) {
            Layer2D& destination = target.requireLayer(layer.layer, layer.objects ? Layer2D::Kind::Object : Layer2D::Kind::Tile);
            for (const auto& [cell, entry] : layer.cells) {
                if (entry.match == Match::Tile || entry.match == Match::Empty) {
                    target.setGid(destination, {offset.x + cell.x, offset.y + cell.y}, entry.match == Match::Tile ? target.translate(source, entry.gid) : 0U);
                }
            }

            for (const Object2D& object : layer.placed) {
                Object2D placed = object;
                placed.id = target.nextObjectId++;
                placed.position += shift;
                if (placed.gid != 0) {
                    placed.gid = target.translate(source, placed.gid);
                }

                destination.objects.push_back(std::move(placed));
            }

            destination.properties = destination.properties.merged(layer.properties);
            target.markLayer(destination);
        }
    }
}

} // namespace haylen::tiled
