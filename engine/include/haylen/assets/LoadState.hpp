#pragma once

#include <array>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::assets {

// Where the load of an asset stands, which every `Handle` tells.
enum class LoadState { Loading, Ready, Failed };

} // namespace haylen::assets

namespace haylen::core {

template <> struct EnumNames<haylen::assets::LoadState> : EnumTable<haylen::assets::LoadState> {
    static constexpr std::array<Entry, 3> kNames{{{"loading", Value::Loading}, {"ready", Value::Ready}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
