#include "platform/ExecutableFolder.hpp"

namespace haylen::platform {

std::optional<std::filesystem::path> ExecutableFolder::get() {
    return std::nullopt;
}

} // namespace haylen::platform
