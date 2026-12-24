#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::tiled {

// A Tiled world file, which places maps side by side in one coordinate space.
struct TiledWorld2D {
    struct Placement {
        std::string path;
        math::Rect2D bounds{};
    };

    // Parses a world stored at `file` inside the package content folder. Maps listed by pattern are matched against the given package files.
    [[nodiscard]] static TiledWorld2D parse(const core::Json& document, std::string_view file, const std::vector<std::string>& files);

    std::vector<Placement> maps;

  private:
    [[nodiscard]] static float readCoordinate(const std::string& capture, const std::string& pattern, std::string_view file);
};

} // namespace haylen::tiled
