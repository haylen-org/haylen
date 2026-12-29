#include "haylen/assets/AssetIds.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

#include "haylen/assets/LoadError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::assets {

void AssetIds::read(const io::Package& package) {
    if (!package.exists(io::Path::kAssetIdsFile)) {
        paths.clear();
        ids.clear();
        return;
    }

    const core::Json document = core::JsonReader::parse(package.readText(io::Path::kAssetIdsFile), io::Path::kAssetIdsFile);
    const core::JsonReader root(document, io::Path::kAssetIdsFile);
    root.requireObject({"ids"});
    const core::JsonReader entries = root.section("ids");
    entries.requireObject();
    std::unordered_map<std::string, std::string> readPaths;
    std::unordered_map<std::string, std::string> readIds;
    for (const auto& [id, path] : entries.getValue().items()) {
        if (!isValid(id)) {
            throw std::invalid_argument("The file \"" + std::string(io::Path::kAssetIdsFile) + "\" holds the id \"" + id + "\", which is not an id of an asset. Run the app with \"haylen app run\", which writes the file again.");
        }

        std::string asset = io::Path::normalizeAsset(entries.at(id).readText());
        readIds.emplace(asset, id);
        readPaths.emplace(id, std::move(asset));
    }

    paths = std::move(readPaths);
    ids = std::move(readIds);
}

bool AssetIds::isReference(std::string_view text) noexcept {
    return text.starts_with(kPrefix);
}

bool AssetIds::isValid(std::string_view id) noexcept {
    if (id.empty() || id.size() > kMaxLength || std::isalnum(static_cast<unsigned char>(id.front())) == 0) {
        return false;
    }

    return std::ranges::all_of(id, [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) != 0 || letter == '.' || letter == '-' || letter == '_'; });
}

std::string_view AssetIds::resolve(std::string_view reference) const {
    if (!isReference(reference)) {
        return reference;
    }

    const std::string_view id = reference.substr(kPrefix.size());
    if (const std::optional<std::string_view> path = findPath(id)) {
        return *path;
    }

    throw LoadError(LoadError::Problem::NotFound, "No asset of the app has the id \"" + std::string(id) + "\". Give the asset that id in a file \"<asset>.id\" beside it, and run the app with \"haylen app run\".");
}

std::string AssetIds::refer(std::string_view path) const {
    const std::optional<std::string_view> id = findId(io::Path::normalizeAsset(path));
    return id ? std::string(kPrefix) + std::string(*id) : std::string(path);
}

std::optional<std::string_view> AssetIds::findPath(std::string_view id) const {
    const auto found = paths.find(std::string(id));
    return found == paths.end() ? std::nullopt : std::optional<std::string_view>(found->second);
}

std::optional<std::string_view> AssetIds::findId(std::string_view path) const {
    const auto found = ids.find(std::string(path));
    return found == ids.end() ? std::nullopt : std::optional<std::string_view>(found->second);
}

} // namespace haylen::assets
