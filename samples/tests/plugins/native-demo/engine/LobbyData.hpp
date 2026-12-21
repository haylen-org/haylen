#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <haylen/contract/HaylenContract.h>

namespace native_demo {

// The data of a lobby of the demo matchmaker, a map of texts, numbers and booleans, which searches filter by.
class LobbyData final {
  public:
    using Value = std::variant<bool, std::int64_t, double, std::string>;

    // Reads a map of texts, numbers and booleans, or null for an empty map, and answers nothing for any other value.
    [[nodiscard]] static std::optional<LobbyData> read(HaylenVariant value);

    // Tells whether the data holds every value of a filter under the same key.
    [[nodiscard]] bool holds(const LobbyData& filter) const;

    // Answers the data as a variant that borrows from this object until its next change or its next view.
    [[nodiscard]] HaylenVariant view();

  private:
    [[nodiscard]] static std::optional<Value> readValue(const HaylenVariant& value);
    [[nodiscard]] static HaylenVariant viewOf(const Value& value);
    [[nodiscard]] static bool same(const Value& left, const Value& right);

    std::map<std::string, Value> entries;
    std::vector<HaylenString> keys;
    std::vector<HaylenVariant> values;
};

} // namespace native_demo
