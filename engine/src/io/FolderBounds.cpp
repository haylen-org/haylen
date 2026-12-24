#include "io/FolderBounds.hpp"

#include <algorithm>
#include <system_error>

namespace haylen::io {

FolderBounds::FolderBounds(const std::filesystem::path& folder) : root(std::filesystem::canonical(folder)) {}

bool FolderBounds::holds(const std::filesystem::path& file) const {
    std::error_code error;
    const std::filesystem::path resolved = std::filesystem::weakly_canonical(file, error);
    if (error) {
        return false;
    }

    return std::ranges::mismatch(root, resolved).in1 == root.end();
}

} // namespace haylen::io
