#include "haylen/2d/physics/CollisionCategories2D.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

namespace haylen::physics2d {

void CollisionCategories2D::readSection(const core::JsonReader& section) {
    const std::optional<core::JsonReader> list = section.find(kKey);
    if (!list) {
        return;
    }

    if (!list->isList() || list->size() > kMaxCategories) {
        list->fail("a list of up to 32 names, such as [\"ground\", \"player\"]");
    }

    std::vector<std::string> read;
    read.reserve(list->size());
    for (std::size_t index = 0; index < list->size(); ++index) {
        const core::JsonReader entry = list->item(index);
        std::string name = entry.readText();
        if (name.empty()) {
            entry.fail("a name that is not empty");
        }

        if (std::ranges::find(read, name) != read.end()) {
            entry.failBecause("repeats the category \"" + name + "\", which an earlier item names.");
        }

        read.push_back(std::move(name));
    }

    names = std::move(read);
}

std::uint32_t CollisionCategories2D::getBit(std::string_view name) const {
    const auto found = std::ranges::find(names, name);
    if (found != names.end()) {
        return std::uint32_t{1} << static_cast<std::uint32_t>(found - names.begin());
    }

    if (names.empty()) {
        throw std::invalid_argument(std::format("No 2D collision category is named \"{}\". Name the categories of the app in \"physics2d.categories\" in \"haylen.json\".", name));
    }

    std::string known;
    for (const std::string& each : names) {
        known += known.empty() ? std::format("\"{}\"", each) : std::format(", \"{}\"", each);
    }

    throw std::invalid_argument(std::format("No 2D collision category is named \"{}\". The categories of \"physics2d.categories\" in \"haylen.json\" are {}.", name, known));
}

} // namespace haylen::physics2d
