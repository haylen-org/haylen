// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `90749bfdf60174afd4ae78e8b7ad94553bdc908e07ddfd43a6c2d87399ad0871`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::input {
// What a listener of an action map hears of an action.
enum class ActionEvent : std::uint32_t {
    Pressed,
    Released,
};

} // namespace haylen::input

namespace haylen::core {

template <> struct EnumNames<haylen::input::ActionEvent> : EnumTable<haylen::input::ActionEvent> {
    static constexpr std::array<Entry, 2> kNames{{{"pressed", Value::Pressed}, {"released", Value::Released}}};
};

} // namespace haylen::core
