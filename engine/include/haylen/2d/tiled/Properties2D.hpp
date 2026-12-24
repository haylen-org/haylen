#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/tiled/Property2D.hpp"

namespace haylen::tiled {

// The custom properties of a map, layer, object, tileset or tile, in the order Tiled lists them.
class Properties2D final {
  public:
    Properties2D() = default;
    explicit Properties2D(std::vector<Property2D> values) : items(std::move(values)) {}

    [[nodiscard]] const std::vector<Property2D>& getItems() const noexcept {
        return items;
    }
    [[nodiscard]] const Property2D* find(std::string_view name) const noexcept;
    [[nodiscard]] bool has(std::string_view name) const noexcept {
        return find(name) != nullptr;
    }
    // Returns the fallback without the property, and throws `std::invalid_argument` for a property that holds another kind of value, such as a text read as true or false.
    [[nodiscard]] bool getBool(std::string_view name, bool fallback) const;
    [[nodiscard]] double getNumber(std::string_view name, double fallback) const;
    [[nodiscard]] std::string getString(std::string_view name, std::string_view fallback) const;

    // Returns these properties with the ones from overrides replacing properties of the same name.
    [[nodiscard]] Properties2D merged(const Properties2D& overrides) const;

  private:
    [[noreturn]] static void failKind(const Property2D& property, std::string_view needs);

    std::vector<Property2D> items;
};

} // namespace haylen::tiled
