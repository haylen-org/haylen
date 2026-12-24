#include "haylen/2d/tiled/TiledWorld2D.hpp"

#include <cmath>
#include <regex>
#include <stdexcept>

#include "2d/tiled/MapParser2D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {

TiledWorld2D TiledWorld2D::parse(const core::Json& document, std::string_view file, const std::vector<std::string>& files) {
    const std::string path = io::Path::normalizeAsset(file);
    const std::string directory{io::Path::directory(path)};
    const core::JsonReader source(document, path);
    source.requireObject();

    TiledWorld2D world;
    for (const core::JsonReader& entry : MapParser2D::listItems(source, "maps")) {
        world.maps.push_back({.path = MapParser2D::resolve(directory, entry.at("fileName").readText()), .bounds = {entry.readFloat("x", 0.0F), entry.readFloat("y", 0.0F), entry.readFloat("width", 0.0F), entry.readFloat("height", 0.0F)}});
    }

    for (const core::JsonReader& pattern : MapParser2D::listItems(source, "patterns")) {
        // A pattern that the regular expressions of the standard library cannot read fails as a value of the file, with the key that holds it.
        const core::JsonReader regexpValue = pattern.at("regexp");
        const std::string regexp = regexpValue.readText();
        std::regex expression;
        try {
            expression = std::regex(regexp);
        } catch (const std::regex_error&) {
            regexpValue.fail("a regular expression");
        }

        const math::Vec2 multiplier{pattern.readFloat("multiplierX", 1.0F), pattern.readFloat("multiplierY", 1.0F)};
        const math::Vec2 offset{pattern.readFloat("offsetX", 0.0F), pattern.readFloat("offsetY", 0.0F)};
        const math::Vec2 size{pattern.readFloat("mapWidth", 0.0F), pattern.readFloat("mapHeight", 0.0F)};
        for (const std::string& candidate : files) {
            if (!directory.empty() && !candidate.starts_with(directory + "/")) {
                continue;
            }

            const std::string relative = directory.empty() ? candidate : candidate.substr(directory.size() + 1);
            std::smatch match;
            if (!std::regex_match(relative, match, expression) || match.size() < 3) {
                continue;
            }

            const math::Vec2 cell{readCoordinate(match[1].str(), regexp, path), readCoordinate(match[2].str(), regexp, path)};
            world.maps.push_back({.path = candidate, .bounds = {cell.x * multiplier.x + offset.x, cell.y * multiplier.y + offset.y, size.x, size.y}});
        }
    }

    return world;
}

// The first two capture groups of a pattern place a map on the grid of the world, so each one holds a whole number.
float TiledWorld2D::readCoordinate(const std::string& capture, const std::string& pattern, std::string_view file) {
    std::size_t used = 0;
    float value = 0.0F;
    try {
        value = std::stof(capture, &used);
    } catch (const std::logic_error&) {
        used = 0;
    }

    if (used == 0 || used != capture.size() || !std::isfinite(value)) {
        throw std::invalid_argument("The pattern \"" + pattern + "\" of the Tiled world \"" + std::string(file) + "\" captures \"" + capture + "\", which is not a number.");
    }

    return value;
}

} // namespace haylen::tiled
