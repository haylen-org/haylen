#pragma once

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/ExtensionReader.hpp"

namespace haylen::gltf {

// The extensions that the code of an app and its plugins read themselves at one moment, which a file that opens then may require. It never changes, so the threads that read files share it.
class ExtensionSet final {
  public:
    struct Entry {
        std::string name;

        // The reader of the data of the extension, or null for one whose data stays as the file holds it.
        std::shared_ptr<const ExtensionReader> reader;
    };

    explicit ExtensionSet(std::vector<Entry> values) : entries(std::move(values)) {}

    // The extensions in the order of their names.
    [[nodiscard]] std::span<const Entry> getEntries() const noexcept {
        return entries;
    }

    // Returns null for an extension that the set lacks.
    [[nodiscard]] const Entry* find(std::string_view name) const noexcept;

  private:
    std::vector<Entry> entries;
};

} // namespace haylen::gltf
