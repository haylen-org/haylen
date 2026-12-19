#pragma once

#include <concepts>
#include <optional>
#include <string_view>
#include <type_traits>

namespace haylen::core {

// The names of the values of an enum, which Lua, the files of the engine and the plugin contract use. Each enum has one specialization in the header that declares it, which derives `EnumTable` and holds the names in `kNames`.
template <typename T> struct EnumNames;

template <typename T>
concept NamedEnum = std::is_enum_v<T> && requires(std::string_view name, T value) {
    { EnumNames<T>::fromName(name) } -> std::same_as<std::optional<T>>;
    { EnumNames<T>::name(value) } -> std::convertible_to<std::string_view>;
};

} // namespace haylen::core
