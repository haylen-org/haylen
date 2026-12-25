#include "runtime/headless/DataFolder.hpp"

namespace haylen::platform::headless {

// The temporary directory of Windows belongs to the user alone, and the device makes the folders of its apps as it writes into them.
std::filesystem::path DataFolder::open() {
    return std::filesystem::temp_directory_path() / "haylen-headless";
}

} // namespace haylen::platform::headless
