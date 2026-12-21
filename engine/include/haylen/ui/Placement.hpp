// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `f80914a1de5a3c4e6fdabec0c86999fdbfb9fe4c959bdc75ffbcd96825e51b46`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {
// Where a GUI lays out its root: inside the safe area, over the whole visible screen, or inside the area of a node of another GUI, such as the middle between the bars of an app.
enum class Placement : std::uint32_t {
    Safe,
    Screen,
    Region,
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Placement> : EnumTable<haylen::ui::Placement> {
    static constexpr std::array<Entry, 3> kNames{{{"safe", Value::Safe}, {"screen", Value::Screen}, {"region", Value::Region}}};
};

} // namespace haylen::core
