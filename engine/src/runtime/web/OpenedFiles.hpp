#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

namespace haylen::platform::web {

// Keeps the files that open an installed web app, which the page receives from the browser, in the file system of the module and hands each copy to the app as a link of the `file` scheme.
class OpenedFiles final {
  public:
    static void open(std::string_view name, const std::uint32_t* buffers, int count);

  private:
    static std::filesystem::path makeFolder();
};

} // namespace haylen::platform::web
