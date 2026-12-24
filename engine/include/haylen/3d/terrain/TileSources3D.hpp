#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "haylen/3d/terrain/TileSource3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedList.hpp"

namespace haylen::terrain3d {

// The sources of terrain tiles that the app and its plugins add by name, which the plugin `haylen.terrain3d` keeps and which plugins of any language reach as the registry `haylen.terrain3d.TileSources3D` of the contract. Streams of scripts take a source by its name.
class TileSources3D final {
  public:
    TileSources3D() = default;

    TileSources3D(const TileSources3D&) = delete;
    TileSources3D& operator=(const TileSources3D&) = delete;

    // Adds a source until its owner ends or the connection is disconnected. The one added last under a name answers for it, and the one before it answers again once that one left. Throws `std::invalid_argument` for a missing source or an empty name.
    core::Connection add(std::string name, std::shared_ptr<TileSource3D> source, core::Lifetime owner);

    // Returns the source that answers for a name, or null.
    [[nodiscard]] std::shared_ptr<TileSource3D> find(std::string_view name) const;

  private:
    struct Named {
        std::string name;
        std::shared_ptr<TileSource3D> source;
    };

    core::OwnedList<const Named> sources;
};

} // namespace haylen::terrain3d
