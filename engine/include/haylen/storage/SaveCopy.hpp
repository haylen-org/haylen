#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::storage {

// One copy of a save slot, as its file holds it on a device or in a save backend: the data, the summary, the save version of the app and the time of the write, with the origin that tells two copies apart. Each write makes an id that no other write has, and the ancestors are the ids of the copies that left a device before it, so the copy that knows the id of another one goes on from it, and two copies that know nothing of each other come from two devices that both played.
class SaveCopy final {
  public:
    // How a copy stands to another one.
    enum class Origin : std::uint8_t {
        Same,
        Ahead,
        Behind,
        Apart,
    };

    // How deep the lists and objects of a file nest, more than the values of a script ever do, so a file from somewhere else never makes the reader recurse without bound.
    static constexpr std::size_t kMaxDepth = 256;

    // How many copies that left a device a copy remembers. A copy that lies further behind counts as apart, which asks the player and loses nothing.
    static constexpr std::size_t kMaxAncestors = 64;

    // Makes the copy of a new write.
    SaveCopy(core::Json data, core::Json summary, std::int64_t savedAt, int version, std::vector<std::string> ancestors = {});

    // Reads the text of a file, and returns nothing for one that is damaged or that another version of Haylen wrote.
    [[nodiscard]] static std::optional<SaveCopy> parse(std::string_view text);

    // Returns the text of the file with its checksum.
    [[nodiscard]] std::string toText() const;

    [[nodiscard]] const std::string& getId() const noexcept {
        return id;
    }
    [[nodiscard]] const std::vector<std::string>& getAncestors() const noexcept {
        return ancestors;
    }
    [[nodiscard]] const core::Json& getData() const noexcept {
        return data;
    }
    [[nodiscard]] const core::Json& getSummary() const noexcept {
        return summary;
    }
    [[nodiscard]] std::int64_t getSavedAt() const noexcept {
        return savedAt;
    }
    [[nodiscard]] int getVersion() const noexcept {
        return version;
    }

    [[nodiscard]] Origin compare(const SaveCopy& other) const noexcept;

    // Notes that the copy leaves the device or came to it, so the writes after it go on from it, and returns whether it was not noted yet.
    bool markShared();

    // Makes the copy that settles a conflict of two others, with the content that the player chose. It is a write of its own that goes on from both, so two copies never know each other and two devices that chose differently meet a conflict again.
    [[nodiscard]] static SaveCopy settle(SaveCopy content, const SaveCopy& first, const SaveCopy& second);

  private:
    static constexpr std::size_t kIdBytes = 16;

    SaveCopy() = default;

    [[nodiscard]] static bool isId(const core::Json& value);
    [[nodiscard]] static std::string checksumOf(const core::Json& saved);
    [[nodiscard]] core::Json toJson() const;
    [[nodiscard]] bool knows(std::string_view other) const noexcept;

    std::string id;
    std::vector<std::string> ancestors;
    core::Json data;
    core::Json summary;
    std::int64_t savedAt = 0;
    int version = 1;
};

} // namespace haylen::storage
