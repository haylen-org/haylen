#pragma once

#include <filesystem>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <unordered_map>

namespace haylen::storage {

// The locks of the files that a storage reads or replaces now, one for each file, so a long read of one file holds up no write of another. Windows refuses to replace or remove a file that another thread is replacing or reading whole, so a read shares the lock of its file and a step that replaces or removes the file takes it alone. Any thread asks for a lock.
class FileLocks final {
  public:
    // Returns the lock of a file, which every caller that names the file shares while one of them holds it. Two names that differ only in the case of their ASCII letters share a lock, since they are one file on Windows.
    [[nodiscard]] std::shared_ptr<std::shared_mutex> get(const std::filesystem::path& file);

  private:
    std::mutex mutex;
    std::unordered_map<std::u8string, std::weak_ptr<std::shared_mutex>> locks;
};

} // namespace haylen::storage
