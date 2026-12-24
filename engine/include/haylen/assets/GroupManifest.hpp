#pragma once

#include <map>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::assets {

// The format of preload groups: a `groups` object that maps each group name to its list of entries, where an entry is a path relative to `content` or an object with `path` and an optional `type` and `options`. A path that ends with `/` names a folder. The asset manager loads the groups, and the delivery rules of `haylen.json` name them.
class GroupManifest final {
  public:
    struct Entry {
        std::string path;
        std::string type{};
        core::Json options = core::Json::object();

        friend bool operator==(const Entry& left, const Entry& right) = default;
    };

    // Reads every group of a manifest by its name. Throws `std::invalid_argument` with the sentence of `core::JsonReader` for a manifest that does not follow the format.
    [[nodiscard]] static std::map<std::string, std::vector<Entry>> read(const core::JsonReader& manifest);

    // Reads the list of entries of one group, where an empty object counts as an empty list.
    [[nodiscard]] static std::vector<Entry> readEntries(const core::JsonReader& entries);

  private:
    [[nodiscard]] static Entry readEntry(const core::JsonReader& item);
};

} // namespace haylen::assets
