#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::storage {

// App preferences kept as one JSON object in user storage. Keys are dotted paths into nested objects, such as `audio.volume.music`, and changes reach the disk on save. Setting a key to `null` removes it.
class Preferences final {
  public:
    explicit Preferences(UserStorage& storage, std::string file = "preferences.json");

    // Replaces the values in memory with the stored file, or with nothing when there is no file yet. A damaged file throws and leaves no values. A file that cannot be read now throws and keeps the values in memory.
    void load();

    // Writes the values. While the file of the first load could not be read, a save reads it again first and puts what the app set over it, or throws and leaves the file as it is.
    void save();

    // Writes a copy of the values with the other operations of the user storage on the I/O pool and answers on the frame thread. The values count as saved from the call until the write fails, which makes them unsaved again.
    core::TaskHandle saveAsync(UserStorage::Done<void> done, core::Lifetime owner = {});

    [[nodiscard]] bool has(std::string_view key) const;
    [[nodiscard]] core::Json get(std::string_view key, const core::Json& defaultValue = nullptr) const;
    // Throws `std::invalid_argument` for a key or a string that is not valid UTF-8 and for a number that is not finite, which JSON cannot hold.
    void set(std::string_view key, core::Json value);
    bool remove(std::string_view key);
    void clear();

    [[nodiscard]] bool isDirty() const noexcept {
        return dirty || writes->failed.load();
    }

    // Whether the file of the first load could not be read, so the values hold only what the app set since.
    [[nodiscard]] bool isUnread() const noexcept {
        return unread;
    }
    [[nodiscard]] const core::Json& getValues() const noexcept {
        return values;
    }

  private:
    // What the writes of the frame thread and of the I/O pool share: the latest save that reached the disk, and whether the last write failed.
    struct Writes {
        std::mutex mutex;
        std::uint64_t latest = 0;
        std::atomic<bool> failed = false;
    };

    void readAgain();
    void markChanged(std::string_view key);
    [[nodiscard]] static std::vector<std::string> splitKey(std::string_view key);
    [[nodiscard]] const core::Json* find(std::string_view key) const;

    UserStorage& userStorage;
    std::string path;
    core::Json values = core::Json::object();
    bool dirty = false;

    // Whether the values began with what the file held, and whether a load failed before that.
    bool known = false;
    bool unread = false;

    // The keys that the app set or removed while the file is unread.
    std::set<std::string> changedKeys;

    // Counts the calls that save, so the writes know their order.
    std::uint64_t saves = 0;
    std::shared_ptr<Writes> writes = std::make_shared<Writes>();
};

} // namespace haylen::storage
