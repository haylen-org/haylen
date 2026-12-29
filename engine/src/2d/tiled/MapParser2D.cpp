#include "2d/tiled/MapParser2D.hpp"

#include <zlib.h>
#include <zstd.h>

#include <algorithm>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>

#include "2d/tiled/TiledNames2D.hpp"
#include "haylen/core/Base64.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::tiled {

// A name of a table of the names that Tiled gives the values of the engine, and a wrong name lists the names that the table holds.
template <typename Names> typename Names::Value MapParser2D::readTiledName(const core::JsonReader& value) {
    const std::string name = value.readText();
    if (const std::optional<typename Names::Value> found = Names::fromName(name)) {
        return *found;
    }

    std::string choices;
    for (std::size_t index = 0; index < Names::kNames.size(); ++index) {
        const bool last = index + 1 == Names::kNames.size();
        choices += index == 0 ? "" : last ? " or " : ", ";
        choices += "\"" + std::string(Names::kNames[index].first) + "\"";
    }

    value.fail(choices);
}

template <typename Value> Value MapParser2D::readField(const core::JsonReader& instance, const std::optional<core::JsonReader>& base, std::string_view key, Value fallback) {
    const std::optional<core::JsonReader> found = findField(instance, base, key);
    return found ? found->read<Value>() : fallback;
}

Map2D MapParser2D::parse(const core::Json& document, std::string_view file, const Map2D::FileReader& reader) {
    Map2D result;
    result.path = io::Path::normalizeAsset(file);
    const std::string directory{io::Path::directory(result.path)};
    const core::JsonReader source(document, result.path);
    source.requireObject();

    result.type = source.readText("class", "");
    if (const std::optional<core::JsonReader> orientation = source.find("orientation")) {
        result.orientation = readTiledName<TiledNames2D::Orientations>(*orientation);
    }

    if (const std::optional<core::JsonReader> order = source.find("renderorder")) {
        result.renderOrder = readTiledName<TiledNames2D::RenderOrders>(*order);
    }

    result.width = source.at("width").read<int>();
    result.height = source.at("height").read<int>();
    result.tileSize = {source.at("tilewidth").readFloat(), source.at("tileheight").readFloat()};
    if (result.width < 0 || result.height < 0) {
        throw std::invalid_argument("The Tiled map \"" + result.path + "\" has a negative size.");
    }

    if (static_cast<std::int64_t>(result.width) * result.height > Map2D::kMaxCells) {
        throw std::invalid_argument("The Tiled map \"" + result.path + "\" has more than the " + std::to_string(Map2D::kMaxCells) + " cells that a map holds.");
    }

    if (!(result.tileSize.x > 0.0F && result.tileSize.y > 0.0F)) {
        throw std::invalid_argument("The Tiled map \"" + result.path + "\" needs a positive tile size.");
    }

    result.infinite = source.readBool("infinite", false);
    source.readInto("hexsidelength", result.hexSideLength);
    if (result.hexSideLength < 0) {
        throw std::invalid_argument("The Tiled map \"" + result.path + "\" has a negative \"hexsidelength\".");
    }

    if (const std::optional<core::JsonReader> axis = source.find("staggeraxis")) {
        result.staggerAxis = readTiledName<TiledNames2D::StaggerAxes>(*axis);
    }

    if (const std::optional<core::JsonReader> index = source.find("staggerindex")) {
        result.staggerIndex = readTiledName<TiledNames2D::StaggerIndices>(*index);
    }

    result.skew = {source.readFloat("skewx", 0.0F), source.readFloat("skewy", 0.0F)};
    if (result.orientation == Map2D::Orientation::Oblique && result.skew.x * result.skew.y == result.tileSize.x * result.tileSize.y) {
        throw std::invalid_argument("The skew of the oblique map \"" + result.path + "\" folds its grid onto a line.");
    }

    result.parallaxOrigin = {source.readFloat("parallaxoriginx", 0.0F), source.readFloat("parallaxoriginy", 0.0F)};
    result.backgroundColor = readOptionalColor(source, "backgroundcolor");
    result.properties = readProperties(source, directory);

    MapParser2D parser(reader, result);
    for (const core::JsonReader& entry : listItems(source, "tilesets")) {
        const auto firstGid = entry.at("firstgid").read<std::uint32_t>();
        const std::optional<core::JsonReader> reference = entry.find("source");
        if (!reference) {
            result.tilesets.push_back({firstGid, parser.readTileset(entry, directory, {})});
            continue;
        }

        const std::string path = resolve(directory, reference->readText());
        const core::Json external = reader(path);
        result.tilesets.push_back({firstGid, parser.readTileset(core::JsonReader(external, path), io::Path::directory(path), path)});
    }

    std::sort(result.tilesets.begin(), result.tilesets.end(), [](const Map2D::TilesetReference& lhs, const Map2D::TilesetReference& rhs) { return lhs.firstGid < rhs.firstGid; });

    for (const core::JsonReader& entry : listItems(source, "layers")) {
        result.layers.push_back(parser.readLayer(entry, directory, 1));
    }

    return result;
}

// A value of a kind that the format does not give it names no file here, and the parser refuses it with its own sentence.
std::vector<std::string> MapParser2D::listFiles(const core::Json& document, std::string_view file) {
    const std::string directory{io::Path::directory(file)};
    std::vector<std::string> files;
    std::vector<const core::Json*> reached{&document};
    for (std::size_t next = 0; next < reached.size(); ++next) {
        const core::Json& value = *reached[next];
        if (!value.is_object()) {
            continue;
        }

        for (const char* key : {"source", "template"}) {
            const auto named = value.find(key);
            if (named != value.end() && named->is_string() && !named->get_ref<const std::string&>().empty()) {
                files.push_back(resolve(directory, named->get_ref<const std::string&>()));
            }
        }

        for (const char* key : {"tilesets", "layers", "objects"}) {
            const auto list = value.find(key);
            if (list != value.end() && list->is_array()) {
                std::ranges::transform(*list, std::back_inserter(reached), [](const core::Json& item) { return &item; });
            }
        }
    }

    return files;
}

std::string MapParser2D::resolve(std::string_view directory, std::string_view relative) {
    return relative.empty() ? std::string{} : io::Path::join(directory, relative);
}

std::vector<core::JsonReader> MapParser2D::listItems(const core::JsonReader& owner, std::string_view key) {
    std::vector<core::JsonReader> items;
    const std::optional<core::JsonReader> list = owner.find(key);
    if (!list) {
        return items;
    }

    list->requireList();
    items.reserve(list->size());
    for (std::size_t index = 0; index < list->size(); ++index) {
        items.push_back(list->item(index));
    }

    return items;
}

std::optional<std::vector<std::uint8_t>> MapParser2D::inflate(const std::vector<std::uint8_t>& compressed, bool gzip, std::size_t expected) {
    z_stream stream{};
    if (inflateInit2(&stream, gzip ? 16 + MAX_WBITS : MAX_WBITS) != Z_OK) {
        return std::nullopt;
    }

    stream.next_in = const_cast<Bytef*>(compressed.data());
    stream.avail_in = static_cast<uInt>(compressed.size());

    // The output may grow one byte past the size the layer expects, which tells data that holds too many cells.
    std::vector<std::uint8_t> output;
    int status = Z_OK;
    while (status == Z_OK && output.size() <= expected) {
        const std::size_t done = output.size();
        const std::size_t step = std::min(expected + 1 - done, kDecompressStep);
        output.resize(done + step);
        stream.next_out = output.data() + done;
        stream.avail_out = static_cast<uInt>(step);
        status = ::inflate(&stream, Z_NO_FLUSH);
        output.resize(done + step - stream.avail_out);
    }

    inflateEnd(&stream);

    if (status != Z_STREAM_END || output.size() != expected) {
        return std::nullopt;
    }

    return output;
}

std::optional<std::vector<std::uint8_t>> MapParser2D::decompressZstd(const std::vector<std::uint8_t>& compressed, std::size_t expected) {
    const std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context(ZSTD_createDCtx(), &ZSTD_freeDCtx);

    if (!context) {
        return std::nullopt;
    }

    ZSTD_inBuffer input{compressed.data(), compressed.size(), 0};

    // The output may grow one byte past the size the layer expects, which tells data that holds too many cells.
    std::vector<std::uint8_t> output;
    std::size_t remaining = 1;
    while (remaining != 0 && output.size() <= expected) {
        const std::size_t done = output.size();
        const std::size_t step = std::min(expected + 1 - done, kDecompressStep);
        output.resize(done + step);
        ZSTD_outBuffer target{output.data() + done, step, 0};
        remaining = ZSTD_decompressStream(context.get(), &target, &input);
        output.resize(done + target.pos);

        if (ZSTD_isError(remaining) != 0U || (target.pos == 0 && input.pos == input.size)) {
            break;
        }
    }

    if (ZSTD_isError(remaining) != 0U || remaining != 0 || output.size() != expected) {
        return std::nullopt;
    }

    return output;
}

std::size_t MapParser2D::countCells(int width, int height, std::string_view layer) const {
    if (width < 0 || height < 0) {
        throw std::invalid_argument("The tile layer \"" + std::string(layer) + "\" of the Tiled map \"" + map.path + "\" has a negative size.");
    }

    const auto columns = static_cast<std::size_t>(width);
    const auto rows = static_cast<std::size_t>(height);
    if (columns != 0 && rows > kMaxCells / columns) {
        throw std::invalid_argument("The tile layer \"" + std::string(layer) + "\" of the Tiled map \"" + map.path + "\" has more cells than a layer can hold.");
    }

    return columns * rows;
}

// A chunk whose cells reach far from the origin would overflow the arithmetic over its cells, so the parser refuses it as a hostile file.
Layer2D::Chunk MapParser2D::readChunkArea(const core::JsonReader& chunk, std::string_view layer) const {
    const std::int64_t x = chunk.at("x").readInteger();
    const std::int64_t y = chunk.at("y").readInteger();
    const std::int64_t width = chunk.at("width").readInteger();
    const std::int64_t height = chunk.at("height").readInteger();
    if (width < 0 || height < 0) {
        throw std::invalid_argument("The tile layer \"" + std::string(layer) + "\" of the Tiled map \"" + map.path + "\" has a negative size.");
    }

    if (!Layer2D::isChunkInReach(x, y, width, height)) {
        throw std::invalid_argument("The chunk at " + std::to_string(x) + ", " + std::to_string(y) + " of the tile layer \"" + std::string(layer) + "\" of the Tiled map \"" + map.path + "\" reaches farther than " + std::to_string(Layer2D::kMaxChunkReach) + " cells from the origin.");
    }

    return {.x = static_cast<int>(x), .y = static_cast<int>(y), .width = static_cast<int>(width), .height = static_cast<int>(height), .gids = {}};
}

std::vector<std::uint32_t> MapParser2D::readTileData(const core::JsonReader& data, std::string_view compression, std::string_view layer, std::size_t cells) const {
    const std::string subject = "The tile data of the layer \"" + std::string(layer) + "\" of the Tiled map \"" + map.path + "\"";
    if (data.isList()) {
        if (data.size() != cells) {
            throw std::invalid_argument(subject + " does not match the size of the layer.");
        }

        // A cell that holds a whole number of 32 bits reads directly, and only another value takes the reader of its item, which names it in its error.
        std::vector<std::uint32_t> gids(cells);
        for (std::size_t index = 0; index < cells; ++index) {
            const core::Json& gid = data.getValue()[index];
            const bool plain = gid.is_number_unsigned() && gid.get<std::uint64_t>() <= std::numeric_limits<std::uint32_t>::max();
            gids[index] = plain ? static_cast<std::uint32_t>(gid.get<std::uint64_t>()) : data.item(index).read<std::uint32_t>();
        }

        return gids;
    }

    if (!data.getValue().is_string()) {
        data.fail("a list of the tiles of the layer or their base64 text");
    }

    std::optional<std::vector<std::uint8_t>> bytes = core::Base64::decode(data.getValue().get_ref<const std::string&>());
    if (!bytes) {
        throw std::invalid_argument(subject + " is not valid base64.");
    }

    const std::size_t expected = cells * 4;
    if (compression == "zlib" || compression == "gzip") {
        bytes = inflate(*bytes, compression == "gzip", expected);
    } else if (compression == "zstd") {
        bytes = decompressZstd(*bytes, expected);
    } else if (!compression.empty()) {
        throw std::invalid_argument("The compression of the tile layer \"" + std::string(layer) + "\" of the Tiled map \"" + map.path + "\" must be \"zlib\", \"gzip\" or \"zstd\", not \"" + std::string(compression) + "\".");
    }

    if (!bytes) {
        throw std::runtime_error(subject + " could not be decompressed.");
    }

    if (bytes->size() != expected) {
        throw std::invalid_argument(subject + " does not match the size of the layer.");
    }

    std::vector<std::uint32_t> gids(cells);
    for (std::size_t index = 0; index < cells; ++index) {
        const std::size_t offset = index * 4;
        const std::vector<std::uint8_t>& raw = *bytes;
        gids[index] = static_cast<std::uint32_t>(raw[offset]) | (static_cast<std::uint32_t>(raw[offset + 1]) << 8U) | (static_cast<std::uint32_t>(raw[offset + 2]) << 16U) | (static_cast<std::uint32_t>(raw[offset + 3]) << 24U);
    }

    return gids;
}

std::optional<math::Color> MapParser2D::readOptionalColor(const core::JsonReader& object, std::string_view key) {
    const std::optional<core::JsonReader> value = object.find(key);
    if (!value) {
        return std::nullopt;
    }

    return value->readColor();
}

// The blend modes of the layers of Tiled, which the renderer draws with the blends of the GPU or, for the modes that mix with what lies below, as groups that read it.
graphics::BlendMode::Type MapParser2D::readBlendMode(const std::string& mode, std::string_view layer) const {
    const std::optional<graphics::BlendMode::Type> found = TiledNames2D::BlendModes::fromName(mode);
    if (!found) {
        throw std::invalid_argument("The layer \"" + std::string(layer) + "\" of the Tiled map \"" + map.path + "\" uses the blend mode \"" + mode + "\", which Tiled does not offer. Layers can use \"normal\", \"add\", \"multiply\", \"screen\", \"overlay\", \"darken\", \"lighten\", \"color-dodge\", \"color-burn\", \"hard-light\", \"soft-light\", \"difference\" or \"exclusion\".");
    }

    return *found;
}

std::string_view MapParser2D::blendModeName(graphics::BlendMode::Type value) {
    if (!TiledNames2D::BlendModes::indexOf(value)) {
        throw std::invalid_argument("A Tiled layer blends with \"normal\", \"add\", \"multiply\", \"screen\", \"overlay\", \"darken\", \"lighten\", \"color-dodge\", \"color-burn\", \"hard-light\", \"soft-light\", \"difference\" or \"exclusion\", not \"" + std::string(core::EnumNames<graphics::BlendMode::Type>::name(value)) + "\".");
    }

    return TiledNames2D::BlendModes::name(value);
}

// Reads a property value as its Tiled type gives it and resolves file values against the content folder, including the items of lists and of lists nested in them. A type that Tiled may add later keeps its value as it is.
core::Json MapParser2D::readValue(std::string_view type, const core::JsonReader& value, std::string_view directory, int depth) {
    if (type == "file") {
        return resolve(directory, value.readText());
    }

    if (type == "string" || type == "color") {
        return value.readText();
    }

    if (type == "bool") {
        return value.readBool();
    }

    if (type == "int" || type == "object") {
        return value.readInteger();
    }

    if (type == "float") {
        return value.readNumber();
    }

    if (type == "class") {
        return value.requireObject().getValue();
    }

    if (type != "list") {
        return value.getValue();
    }

    value.requireList();
    if (depth >= Map2D::kMaxNesting) {
        throw std::invalid_argument("The list properties of a Tiled map nest deeper than " + std::to_string(Map2D::kMaxNesting) + " levels.");
    }

    core::Json items = core::Json::array();
    for (std::size_t index = 0; index < value.size(); ++index) {
        const core::JsonReader entry = value.item(index);
        core::Json item = entry.requireObject().getValue();
        const std::string itemType = entry.readText("type", "string");
        if (const std::optional<core::JsonReader> propertyType = entry.find("propertytype")) {
            item["propertytype"] = propertyType->readText();
        }

        const std::optional<core::JsonReader> itemValue = entry.find("value");
        item["value"] = itemValue ? readValue(itemType, *itemValue, directory, depth + 1) : core::Json();
        items.push_back(std::move(item));
    }

    return items;
}

Properties2D MapParser2D::readProperties(const core::JsonReader& owner, std::string_view directory) {
    std::vector<Property2D> items;
    for (const core::JsonReader& entry : listItems(owner, "properties")) {
        Property2D property{.name = entry.at("name").readText(), .type = entry.readText("type", "string"), .propertyType = entry.readText("propertytype", "")};
        if (const std::optional<core::JsonReader> value = entry.find("value")) {
            property.value = readValue(property.type, *value, directory, 0);
        }

        items.push_back(std::move(property));
    }

    return Properties2D(std::move(items));
}

std::vector<math::Vec2> MapParser2D::readPoints(const core::JsonReader& points) {
    points.requireList();
    std::vector<math::Vec2> result;
    result.reserve(points.size());
    for (std::size_t index = 0; index < points.size(); ++index) {
        const core::JsonReader point = points.item(index);
        result.push_back({point.at("x").readFloat(), point.at("y").readFloat()});
    }

    return result;
}

// The reader of a field of an object, which an instance of a template sets itself or else takes from its template, field by field.
std::optional<core::JsonReader> MapParser2D::findField(const core::JsonReader& instance, const std::optional<core::JsonReader>& base, std::string_view key) {
    std::optional<core::JsonReader> found = instance.find(key);
    if (found || !base) {
        return found;
    }

    return base->find(key);
}

Object2D MapParser2D::readObject(const core::JsonReader& source, std::string_view directory) const {
    Properties2D properties = readProperties(source, directory);
    std::string templatePath;
    core::Json templateDocument;
    std::optional<core::JsonReader> base;
    std::optional<std::uint32_t> templateGid;

    // Template objects give defaults that the instance overrides field by field and property by property.
    if (const std::optional<core::JsonReader> reference = source.find("template")) {
        templatePath = resolve(directory, reference->readText());
        templateDocument = read(templatePath);
        const core::JsonReader templateFile(templateDocument, templatePath);
        base = templateFile.at("object").requireObject();
        properties = readProperties(*base, io::Path::directory(templatePath)).merged(properties);

        const std::optional<core::JsonReader> baseGid = base->find("gid");
        if (baseGid && !source.find("gid")) {
            templateGid = readTemplateGid(templateFile, templatePath, baseGid->read<std::uint32_t>());
        }
    }

    Object2D result{
        .id = readField<std::uint32_t>(source, base, "id", 0U),
        .name = readField<std::string>(source, base, "name", {}),
        .type = readField<std::string>(source, base, "type", {}),
        .position = {readField(source, base, "x", 0.0F), readField(source, base, "y", 0.0F)},
        .size = {readField(source, base, "width", 0.0F), readField(source, base, "height", 0.0F)},
        .rotation = math::Math::radians(readField(source, base, "rotation", 0.0F)),
        .visible = readField(source, base, "visible", true),
        .opacity = readField(source, base, "opacity", 1.0F),
        .gid = templateGid ? *templateGid : readField<std::uint32_t>(source, base, "gid", 0U),
        .properties = std::move(properties),
        .templatePath = std::move(templatePath),
    };

    const std::optional<core::JsonReader> text = findField(source, base, "text");
    const std::optional<core::JsonReader> polygon = findField(source, base, "polygon");
    const std::optional<core::JsonReader> polyline = findField(source, base, "polyline");
    if (result.gid != 0) {
        result.shape = Object2D::Shape::Tile;
    } else if (text) {
        result.shape = Object2D::Shape::Text;
        const std::optional<core::JsonReader> horizontal = text->find("halign");
        const std::optional<core::JsonReader> vertical = text->find("valign");
        result.text = {
            .text = text->readText("text", ""),
            .fontFamily = text->readText("fontfamily", "sans-serif"),
            .pixelSize = text->readFloat("pixelsize", 16.0F),
            .wrap = text->readBool("wrap", false),
            .color = readOptionalColor(*text, "color").value_or(math::Color::black()),
            .bold = text->readBool("bold", false),
            .italic = text->readBool("italic", false),
            .underline = text->readBool("underline", false),
            .strikeout = text->readBool("strikeout", false),
            .kerning = text->readBool("kerning", true),
            .horizontalAlign = horizontal ? readTiledName<TiledNames2D::HorizontalAligns>(*horizontal) : Object2D::HorizontalAlign::Left,
            .verticalAlign = vertical ? readTiledName<TiledNames2D::VerticalAligns>(*vertical) : Object2D::VerticalAlign::Top,
        };
    } else if (readField(source, base, "ellipse", false)) {
        result.shape = Object2D::Shape::Ellipse;
    } else if (readField(source, base, "capsule", false)) {
        result.shape = Object2D::Shape::Capsule;
    } else if (readField(source, base, "point", false)) {
        result.shape = Object2D::Shape::Point;
    } else if (polygon) {
        result.shape = Object2D::Shape::Polygon;
        result.points = readPoints(*polygon);
    } else if (polyline) {
        result.shape = Object2D::Shape::Polyline;
        result.points = readPoints(*polyline);
    }

    return result;
}

// Tile templates store a gid of their own tileset, which the map also lists under a different first gid.
std::uint32_t MapParser2D::readTemplateGid(const core::JsonReader& document, std::string_view file, std::uint32_t gid) const {
    const core::JsonReader reference = document.at("tileset");
    const std::string source = resolve(io::Path::directory(file), reference.at("source").readText());
    const std::uint32_t local = Map2D::tileId(gid) - reference.at("firstgid").read<std::uint32_t>();
    for (const Map2D::TilesetReference& candidate : map.tilesets) {
        if (candidate.tileset->path == source) {
            return (gid & Map2D::kFlagMask) | (candidate.firstGid + local);
        }
    }

    throw std::invalid_argument("The tile template \"" + std::string(file) + "\" uses the tileset \"" + source + "\", which the Tiled map \"" + map.path + "\" does not list.");
}

std::shared_ptr<Tileset2D> MapParser2D::readTileset(const core::JsonReader& document, std::string_view directory, std::string path) const {
    auto tileset = std::make_shared<Tileset2D>();
    tileset->name = document.readText("name", "");
    tileset->type = document.readText("class", "");
    tileset->path = std::move(path);
    tileset->image = resolve(directory, document.readText("image", ""));
    tileset->transparentColor = readOptionalColor(document, "transparentcolor");
    tileset->imageSize = {document.readFloat("imagewidth", 0.0F), document.readFloat("imageheight", 0.0F)};
    tileset->tileSize = {document.at("tilewidth").readFloat(), document.at("tileheight").readFloat()};
    document.readInto("columns", tileset->columns);
    document.readInto("tilecount", tileset->tileCount);
    document.readInto("margin", tileset->margin);
    document.readInto("spacing", tileset->spacing);
    if (const std::optional<core::JsonReader> offset = document.find("tileoffset")) {
        tileset->tileOffset = {offset->readFloat("x", 0.0F), offset->readFloat("y", 0.0F)};
    }

    if (const std::optional<core::JsonReader> alignment = document.find("objectalignment")) {
        tileset->objectAlignment = readTiledName<TiledNames2D::ObjectAlignments>(*alignment);
    }

    tileset->renderGridSize = document.readText("tilerendersize", "tile") == "grid";
    tileset->preserveAspect = document.readText("fillmode", "stretch") == "preserve-aspect-fit";
    tileset->grid.size = tileset->tileSize;
    if (const std::optional<core::JsonReader> grid = document.find("grid")) {
        tileset->grid = {.isometric = grid->readText("orientation", "orthogonal") == "isometric", .size = {grid->readFloat("width", tileset->tileSize.x), grid->readFloat("height", tileset->tileSize.y)}};
    }

    if (const std::optional<core::JsonReader> turns = document.find("transformations")) {
        tileset->transformations = {.flipHorizontal = turns->readBool("hflip", false), .flipVertical = turns->readBool("vflip", false), .rotate = turns->readBool("rotate", false), .preferUntransformed = turns->readBool("preferuntransformed", false)};
    }

    tileset->properties = readProperties(document, directory);

    for (const core::JsonReader& entry : listItems(document, "tiles")) {
        Tile2D tile = readTile(entry, directory);
        tileset->tiles.emplace(tile.id, std::move(tile));
    }

    for (const core::JsonReader& entry : listItems(document, "wangsets")) {
        tileset->wangSets.push_back(readWangSet(entry, directory));
    }

    return tileset;
}

Tile2D MapParser2D::readTile(const core::JsonReader& entry, std::string_view directory) const {
    Tile2D tile{.id = entry.at("id").read<std::uint32_t>(), .type = entry.readText("type", ""), .properties = readProperties(entry, directory), .probability = entry.readFloat("probability", 1.0F)};
    if (tile.probability < 0.0F) {
        entry.at("probability").fail("a number of 0 or more");
    }

    for (const core::JsonReader& frame : listItems(entry, "animation")) {
        tile.animation.push_back({.tileId = frame.at("tileid").read<std::uint32_t>(), .duration = frame.at("duration").readFloat() / 1000.0F});
    }

    if (const std::optional<core::JsonReader> group = entry.find("objectgroup")) {
        for (const core::JsonReader& object : listItems(*group, "objects")) {
            tile.collision.push_back(readObject(object, directory));
        }
    }

    if (const std::optional<core::JsonReader> image = entry.find("image")) {
        tile.image = resolve(directory, image->readText());
        const math::Vec2 imageSize{entry.readFloat("imagewidth", 0.0F), entry.readFloat("imageheight", 0.0F)};
        tile.source = {entry.readFloat("x", 0.0F), entry.readFloat("y", 0.0F), entry.readFloat("width", imageSize.x), entry.readFloat("height", imageSize.y)};
    }

    return tile;
}

WangSet2D MapParser2D::readWangSet(const core::JsonReader& entry, std::string_view directory) {
    WangSet2D set{.name = entry.readText("name", ""), .type = entry.readText("class", ""), .tile = readField<std::int32_t>(entry, std::nullopt, "tile", -1), .properties = readProperties(entry, directory)};
    if (const std::optional<core::JsonReader> kind = entry.find("type")) {
        set.kind = readTiledName<TiledNames2D::WangKinds>(*kind);
    }

    for (const core::JsonReader& color : listItems(entry, "colors")) {
        set.colors.push_back({
            .name = color.readText("name", ""),
            .type = color.readText("class", ""),
            .color = readOptionalColor(color, "color").value_or(math::Color::white()),
            .tile = readField<std::int32_t>(color, std::nullopt, "tile", -1),
            .probability = color.readFloat("probability", 1.0F),
            .properties = readProperties(color, directory),
        });
    }

    // The eight colors of a tile, its edges and corners from the top clockwise, number the colors of the set from 1, and 0 marks none.
    for (const core::JsonReader& tile : listItems(entry, "wangtiles")) {
        WangSet2D::Tile wang{.tileId = tile.at("tileid").read<std::uint32_t>()};
        const core::JsonReader ids = tile.at("wangid").requireList();
        const std::size_t count = std::min(ids.size(), wang.wangId.size());
        for (std::size_t corner = 0; corner < count; ++corner) {
            wang.wangId[corner] = ids.item(corner).read<std::uint8_t>();
        }

        set.tiles.push_back(wang);
    }

    return set;
}

void MapParser2D::takeCells(std::size_t cells) {
    totalCells += cells;
    if (totalCells > static_cast<std::size_t>(Map2D::kMaxTotalCells)) {
        throw std::invalid_argument("The tile layers of the Tiled map \"" + map.path + "\" hold more than the " + std::to_string(Map2D::kMaxTotalCells) + " cells that a map holds in all.");
    }
}

Layer2D MapParser2D::readLayer(const core::JsonReader& entry, std::string_view directory, int depth) {
    if (depth > Map2D::kMaxNesting) {
        throw std::invalid_argument("The Tiled map \"" + map.path + "\" nests its group layers deeper than " + std::to_string(Map2D::kMaxNesting) + " levels.");
    }

    const std::string name = entry.readText("name", "");
    const core::JsonReader type = entry.at("type");
    const std::string kind = type.readText();
    const std::string mode = entry.readText("mode", "normal");
    // Tiled draws the layers of a group with their own blend modes and never blends a group as a whole, so a group mode would change nothing on screen.
    if (kind == "group" && mode != "normal") {
        throw std::invalid_argument("The group layer \"" + name + "\" of the Tiled map \"" + map.path + "\" uses the blend mode \"" + mode + "\", which Tiled does not apply to the layers inside it. Set the blend mode on those layers.");
    }

    Layer2D layer{
        .id = entry.at("id").read<std::uint32_t>(),
        .name = name,
        .type = entry.readText("class", ""),
        .visible = entry.readBool("visible", true),
        .opacity = entry.readFloat("opacity", 1.0F),
        .blend = readBlendMode(mode, name),
        .offset = {entry.readFloat("offsetx", 0.0F), entry.readFloat("offsety", 0.0F)},
        .parallax = {entry.readFloat("parallaxx", 1.0F), entry.readFloat("parallaxy", 1.0F)},
        .tint = readOptionalColor(entry, "tintcolor").value_or(math::Color::white()),
        .properties = readProperties(entry, directory),
    };

    if (kind == "tilelayer") {
        layer.kind = Layer2D::Kind::Tile;
        entry.readInto("width", layer.width);
        entry.readInto("height", layer.height);
        const std::string compression = entry.readText("compression", "");
        layer.infinite = entry.find("chunks").has_value();
        if (layer.infinite) {
            for (const core::JsonReader& chunk : listItems(entry, "chunks")) {
                Layer2D::Chunk parsed = readChunkArea(chunk, name);
                const std::size_t cells = countCells(parsed.width, parsed.height, name);
                takeCells(cells);
                parsed.gids = readTileData(chunk.at("data"), compression, name, cells);
                layer.chunks.push_back(std::move(parsed));
            }
        } else {
            const std::size_t cells = countCells(layer.width, layer.height, name);
            takeCells(cells);
            layer.gids = readTileData(entry.at("data"), compression, name, cells);
        }
    } else if (kind == "objectgroup") {
        layer.kind = Layer2D::Kind::Object;
        layer.indexDrawOrder = entry.readText("draworder", "topdown") == "index";
        layer.color = readOptionalColor(entry, "color");
        for (const core::JsonReader& object : listItems(entry, "objects")) {
            layer.objects.push_back(readObject(object, directory));
        }
    } else if (kind == "imagelayer") {
        layer.kind = Layer2D::Kind::Image;
        layer.image = resolve(directory, entry.readText("image", ""));
        layer.transparentColor = readOptionalColor(entry, "transparentcolor");
        layer.imageSize = {entry.readFloat("imagewidth", 0.0F), entry.readFloat("imageheight", 0.0F)};
        layer.repeatX = entry.readBool("repeatx", false);
        layer.repeatY = entry.readBool("repeaty", false);
    } else if (kind == "group") {
        layer.kind = Layer2D::Kind::Group;
        for (const core::JsonReader& child : listItems(entry, "layers")) {
            layer.layers.push_back(readLayer(child, directory, depth + 1));
        }
    } else {
        type.fail(R"("tilelayer", "objectgroup", "imagelayer" or "group")");
    }

    return layer;
}

} // namespace haylen::tiled
