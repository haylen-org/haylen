#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace haylen::io {
class Package;
}

namespace haylen::assets {

// The ids of the assets of a package, which stay the same when an asset moves, so the references that scenes, prefabs and other saved files keep find the asset wherever it lies. An asset takes an id from a file `<asset>.id` beside it, which holds the id, and the tooling joins every id of the app and its plugins into the index `haylen-asset-ids.json` of the package. A reference `id:<id>` names an asset by its id wherever a path of an asset does.
class AssetIds final {
  public:
    static constexpr std::string_view kPrefix = "id:";

    // An id is at most this many letters, digits, dots, dashes and underscores, starting with a letter or a digit.
    static constexpr std::size_t kMaxLength = 128;

    // Reads the index of the package, and holds no id for a package without one. Throws `std::invalid_argument` for an index that is not an object of the asset path of each valid id, naming the file, and keeps the ids it held.
    void read(const io::Package& package);

    [[nodiscard]] static bool isReference(std::string_view text) noexcept;
    [[nodiscard]] static bool isValid(std::string_view id) noexcept;

    // Returns the asset path that a reference names: the asset of an id for `id:<id>`, and any other text as it is. Throws `LoadError` with `LoadError::Problem::NotFound` for an id that no asset of the package has.
    [[nodiscard]] std::string_view resolve(std::string_view reference) const;

    // Returns the reference that saved files keep for an asset path: `id:<id>` for an asset with an id, and the path otherwise.
    [[nodiscard]] std::string refer(std::string_view path) const;

    [[nodiscard]] std::optional<std::string_view> findPath(std::string_view id) const;
    [[nodiscard]] std::optional<std::string_view> findId(std::string_view path) const;

    [[nodiscard]] std::size_t size() const noexcept {
        return paths.size();
    }

  private:
    std::unordered_map<std::string, std::string> paths;
    std::unordered_map<std::string, std::string> ids;
};

} // namespace haylen::assets
