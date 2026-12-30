#include "storage/FileLocks.hpp"

#include <algorithm>
#include <utility>

namespace haylen::storage {

std::shared_ptr<std::shared_mutex> FileLocks::get(const std::filesystem::path& file) {
    std::u8string name = file.generic_u8string();
    std::ranges::transform(name, name.begin(), [](char8_t letter) { return letter >= u8'A' && letter <= u8'Z' ? static_cast<char8_t>(letter - u8'A' + u8'a') : letter; });

    const std::scoped_lock lock(mutex);
    std::erase_if(locks, [](const auto& entry) { return entry.second.expired(); });
    std::weak_ptr<std::shared_mutex>& kept = locks[std::move(name)];
    std::shared_ptr<std::shared_mutex> found = kept.lock();
    if (!found) {
        found = std::make_shared<std::shared_mutex>();
        kept = found;
    }

    return found;
}

} // namespace haylen::storage
