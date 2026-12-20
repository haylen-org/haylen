#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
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

    // Replaces the values in memory with the stored file, or with nothing when there is no file yet. A file that cannot be read throws and keeps the values in memory.
    void load();
    void save();

    // Writes a copy of the values with the other operations of the user storage on the I/O pool and answers on the frame thread. The values count as saved from the call until the write fails, which makes them unsaved again.
    core::TaskHandle saveAsync(UserStorage::Done<std::monostate> done, core::Lifetime owner = {});

    [[nodiscard]] bool has(std::string_view key) const;
    [[nodiscard]] core::Json get(std::string_view key, const core::Json& defaultValue = nullptr) const;
    // Throws `std::invalid_argument` for a key or a string that is not valid UTF-8 and for a number that is not finite, which JSON cannot hold.
    void set(std::string_view key, core::Json value);
    bool remove(std::string_view key);
    void clear();

    [[nodiscard]] bool isDirty() const noexcept {
        return dirty || unsaved->load();
    }
    [[nodiscard]] const core::Json& getValues() const noexcept {
        return values;
    }

  private:
    [[nodiscard]] static std::vector<std::string> splitKey(std::string_view key);
    [[nodiscard]] const core::Json* find(std::string_view key) const;

    UserStorage& userStorage;
    std::string path;
    core::Json values = core::Json::object();
    bool dirty = false;

    // Whether the last write of the values failed, which the I/O pool sets.
    std::shared_ptr<std::atomic<bool>> unsaved = std::make_shared<std::atomic<bool>>(false);
};

} // namespace haylen::storage
