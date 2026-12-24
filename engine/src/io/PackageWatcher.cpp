#include "haylen/io/PackageWatcher.hpp"

#include <algorithm>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>

#include "haylen/io/Path.hpp"

namespace haylen::io {

PackageWatcher::PackageWatcher(std::filesystem::path folder, Wait wait) : root(std::move(folder)), waitToSettle(std::move(wait)), files(snapshot()) {}

void PackageWatcher::waitSettleTime() {
    std::this_thread::sleep_for(kSettleTime);
}

void PackageWatcher::setRules(std::vector<Rule> value) {
    const std::scoped_lock lock(rulesMutex);
    rules = std::move(value);
}

std::vector<PackageWatcher::Rule> PackageWatcher::getRules() const {
    const std::scoped_lock lock(rulesMutex);
    return rules;
}

bool PackageWatcher::isIgnored(std::string_view path) {
    std::size_t start = 0;
    while (start < path.size()) {
        const std::size_t end = std::min(path.find('/', start), path.size());
        const std::string_view segment = path.substr(start, end - start);
        if (segment.starts_with('.') || segment.starts_with('#') || segment.ends_with('~')) {
            return true;
        }

        start = end + 1;
    }

    return std::ranges::find(kBackupExtensions, Path::extension(path)) != kBackupExtensions.end();
}

bool PackageWatcher::isPackageFolder(std::string_view folder) {
    std::string_view relative = folder;
    if (Path::isInside(folder, Path::kPluginsDirectory)) {
        const std::string_view inPlugin = folder.substr(Path::kPluginsDirectory.size() + 1);
        const std::size_t slash = inPlugin.find('/');
        if (slash == std::string_view::npos) {
            return false;
        }

        relative = inPlugin.substr(slash + 1);
    }

    for (const std::string_view entry : {Path::kSourceDirectory, Path::kContentDirectory}) {
        if (relative == entry || Path::isInside(relative, entry)) {
            return true;
        }
    }

    return false;
}

bool PackageWatcher::matches(const Rule& rule, std::string_view path) {
    const bool inFolder = rule.folder.empty() || Path::isInside(path, rule.folder);
    const bool ofExtension = rule.extension.empty() || Path::extension(path) == rule.extension;
    return inFolder && ofExtension && !isIgnored(path);
}

bool PackageWatcher::watches(std::span<const Rule> watchRules, std::string_view path) {
    return isWatched(path) || (isPackageFolder(Path::directory(path)) && std::ranges::any_of(watchRules, [path](const Rule& rule) { return matches(rule, path); }));
}

bool PackageWatcher::isWatched(std::string_view path) {
    if (isIgnored(path)) {
        return false;
    }

    if (path == Path::kAppConfigFile || path == Path::kAssetIdsFile || Path::isInside(path, Path::kContentDirectory)) {
        return true;
    }

    if (!Path::isInside(path, Path::kPluginsDirectory)) {
        return false;
    }

    // A plugin counts with its manifest and its content, never with its native parts.
    const std::string_view inPlugin = path.substr(Path::kPluginsDirectory.size() + 1);
    const std::size_t slash = inPlugin.find('/');
    if (slash == std::string_view::npos) {
        return false;
    }

    const std::string_view relative = inPlugin.substr(slash + 1);
    return relative == Path::kPluginManifestFile || Path::isInside(relative, Path::kContentDirectory);
}

PackageWatcher::Stamp PackageWatcher::stamp(const std::string& path) const {
    std::error_code error;
    const std::filesystem::path file = root / path;
    Stamp result{.time = std::filesystem::last_write_time(file, error)};
    if (!error) {
        result.size = std::filesystem::file_size(file, error);
    }

    return error ? Stamp{} : result;
}

std::map<std::string, PackageWatcher::Stamp> PackageWatcher::snapshot() const {
    std::map<std::string, Stamp> found;
    std::error_code error;
    // The stamps come from the files themselves, as the scan reads them after it waits, never from the listing of their folder, whose sizes and times Windows updates only some time after a write.
    // clang-format off
    const auto record = [&](const std::filesystem::directory_entry& entry) {
        if (!entry.is_regular_file(error)) {
            return;
        }

        std::string path = entry.path().lexically_relative(root).generic_string();
        if (isIgnored(path)) {
            return;
        }

        if (const Stamp current = stamp(path); current != Stamp{}) {
            found.emplace(std::move(path), current);
        }
    };
    // clang-format on

    const auto options = std::filesystem::directory_options::follow_directory_symlink | std::filesystem::directory_options::skip_permission_denied;
    // clang-format off
    const auto recordFolder = [&](const std::filesystem::path& folder) {
        for (auto iterator = std::filesystem::recursive_directory_iterator(folder, options, error); iterator != std::filesystem::recursive_directory_iterator(); iterator.increment(error)) {
            if (error) {
                break;
            }

            record(*iterator);
        }
    };
    // clang-format on

    // Only the package entries count, so the platform projects and build outputs that share the folder, and the native parts of the plugins, are never scanned.
    record(std::filesystem::directory_entry(root / Path::kAppConfigFile, error));
    record(std::filesystem::directory_entry(root / Path::kAssetIdsFile, error));
    recordFolder(root / Path::kSourceDirectory);
    recordFolder(root / Path::kContentDirectory);

    for (auto plugin = std::filesystem::directory_iterator(root / Path::kPluginsDirectory, options, error); plugin != std::filesystem::directory_iterator(); plugin.increment(error)) {
        if (error) {
            break;
        }

        const std::filesystem::path folder = plugin->path();
        record(std::filesystem::directory_entry(folder / Path::kPluginManifestFile, error));
        recordFolder(folder / Path::kSourceDirectory);
        recordFolder(folder / Path::kContentDirectory);
    }

    return found;
}

// A file that no rule names yet keeps its stamp, so a change of it counts once a rule names it, and a file whose size or time moved while the scan waited is still being written, so it keeps its stamp too and the next scan reports it once it settled.
std::vector<std::string> PackageWatcher::scan() {
    const std::vector<Rule> watchRules = getRules();
    const std::map<std::string, Stamp> current = snapshot();
    std::vector<std::string> changed;
    for (const auto& [path, found] : current) {
        const auto previous = files.find(path);
        const bool moved = previous == files.end() || previous->second != found;
        if (moved && watches(watchRules, path)) {
            changed.push_back(path);
        }
    }

    for (const auto& [path, found] : files) {
        if (!current.contains(path) && watches(watchRules, path)) {
            changed.push_back(path);
        }
    }

    if (changed.empty()) {
        return changed;
    }

    waitToSettle();
    // clang-format off
    std::erase_if(changed, [&](const std::string& path) {
        const auto seen = current.find(path);
        const Stamp before = seen == current.end() ? Stamp{} : seen->second;
        return stamp(path) != before;
    });
    // clang-format on

    for (const std::string& path : changed) {
        if (const auto seen = current.find(path); seen != current.end()) {
            files.insert_or_assign(path, seen->second);
        } else {
            files.erase(path);
        }
    }

    std::ranges::sort(changed);
    return changed;
}

} // namespace haylen::io
