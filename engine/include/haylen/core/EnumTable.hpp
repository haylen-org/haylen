#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::core {

// The one lookup of the names of an enum. A class that derives it holds the names in a constant `kNames`, an array of `Entry` with one name for each value, and gets `fromName`, `name`, `indexOf` and `values` from it. Every `EnumNames` specialization derives it, and a table of the names that a file format of others gives the values, such as the draw orders of Tiled, is a class of its own that names itself as `Names`.
template <typename T, typename Names = EnumNames<T>> class EnumTable {
  public:
    using Value = T;
    using Entry = std::pair<std::string_view, T>;

    [[nodiscard]] static constexpr std::optional<T> fromName(std::string_view name) noexcept {
        for (const Entry& entry : Names::kNames) {
            if (entry.first == name) {
                return entry.second;
            }
        }

        return std::nullopt;
    }

    // The name of a value, which every value of the enum has, so a value outside the table is an error of the engine.
    [[nodiscard]] static constexpr std::string_view name(T value) {
        for (const Entry& entry : Names::kNames) {
            if (entry.second == value) {
                return entry.first;
            }
        }

        throw std::logic_error("Haylen hit an internal error while it named a value. Please report it.");
    }

    // The place of a value in `kNames`, which tools that list the names, such as the inspector, number the values by.
    [[nodiscard]] static constexpr std::optional<std::size_t> indexOf(T value) noexcept {
        for (std::size_t index = 0; index < Names::kNames.size(); ++index) {
            if (Names::kNames[index].second == value) {
                return index;
            }
        }

        return std::nullopt;
    }

    // Every value of the enum, in the order of `kNames`.
    [[nodiscard]] static constexpr auto values() noexcept {
        std::array<T, Names::kNames.size()> every{};
        for (std::size_t index = 0; index < every.size(); ++index) {
            every[index] = Names::kNames[index].second;
        }

        return every;
    }
};

} // namespace haylen::core
