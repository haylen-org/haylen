#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Variant.hpp"

namespace haylen::ai {

// Named values that the nodes of a behavior tree share, such as the current target or the last place the player was seen. Each value is a `core::Variant`, so the tools of the engine, such as the inspector, show the values of any blackboard, and a C++ object takes part as a reference of the variant.
class Blackboard final {
  public:
    using Values = std::map<std::string, core::Variant, std::less<>>;

    void set(std::string key, core::Variant value) {
        values.insert_or_assign(std::move(key), std::move(value));
    }

    // Returns the value, or null when the key is missing.
    [[nodiscard]] const core::Variant* find(std::string_view key) const {
        const auto found = values.find(key);
        return found == values.end() ? nullptr : &found->second;
    }
    [[nodiscard]] core::Variant* find(std::string_view key) {
        const auto found = values.find(key);
        return found == values.end() ? nullptr : &found->second;
    }

    [[nodiscard]] bool has(std::string_view key) const {
        return values.find(key) != values.end();
    }
    void erase(std::string_view key) {
        const auto found = values.find(key);
        if (found != values.end()) {
            values.erase(found);
        }
    }
    void clear() noexcept {
        values.clear();
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return values.size();
    }

    // Returns every value by its key, in the order of the keys.
    [[nodiscard]] const Values& getValues() const noexcept {
        return values;
    }

  private:
    Values values;
};

} // namespace haylen::ai
