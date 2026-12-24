#pragma once

#include <filesystem>

namespace haylen::io {

// The bounds of a folder whose files come from outside the app, such as a mod or an address that a script wrote, so a link inside the folder reaches no file outside it.
class FolderBounds final {
  public:
    // Takes a folder that exists.
    explicit FolderBounds(const std::filesystem::path& folder);

    // Whether the file lies in the folder once every link on its path is followed. A file that does not exist lies where the part of its path that exists leads.
    [[nodiscard]] bool holds(const std::filesystem::path& file) const;

  private:
    std::filesystem::path root;
};

} // namespace haylen::io
