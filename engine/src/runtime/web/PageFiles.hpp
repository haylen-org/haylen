#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/math/Vec2.hpp"

namespace haylen::platform::web {

// Keeps the files that the page receives from the browser in the file system of the module, where the app reads them by a path: a file that opens an installed web app reaches the app as a link of the `file` scheme, and the files dropped on the canvas reach it as one drop.
class PageFiles final {
  public:
    static void open(std::string_view name, const std::uint32_t* buffers, int count);

    // Takes the files of a drop, with their names as a JSON list and the bytes of each one in its buffer, and where they fell in framebuffer pixels.
    static void drop(std::string_view names, const std::uint32_t* buffers, int count, math::Vec2 position);

  private:
    // Writes a file into a folder of its own, or logs why the app does not receive it.
    [[nodiscard]] static std::optional<std::filesystem::path> keep(std::string_view name, std::span<const std::byte> bytes);
    [[nodiscard]] static std::filesystem::path makeFolder();
};

} // namespace haylen::platform::web
