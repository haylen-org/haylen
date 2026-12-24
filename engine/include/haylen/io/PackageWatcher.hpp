#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::io {

// Notices the files of `haylen.json`, the index of the ids of the assets, `source`, `content` and the `plugin.json` and `source` folder of every plugin that were added, changed or removed in a package folder since the previous scan, for reloading an app while it is being made. Hidden files and backup files never count, and files under the source folders that are not Lua count only when a rule names them, so the swap and backup files of editors change nothing.
class PackageWatcher final {
  public:
    // Files of the package that count besides those that hot reload reads: the files of a folder of the source or the content of the app or a plugin, of an extension in every one of those folders, or of an extension in one folder, such as the sources of the runtime of another language. Hidden files and backup files never count.
    struct Rule {
        std::string folder;
        std::string extension;
    };

    // How long a scan that found changes waits before it looks at them again, so a file that an editor or a copy is still writing waits for the next scan.
    static constexpr std::chrono::milliseconds kSettleTime{50};

    // Runs between the two looks of a scan that found changes, waiting `kSettleTime` by default. A test hands a wait of its own that writes files, so a scan meets a file that is still being written at a moment the test chooses.
    using Wait = std::function<void()>;

    // Takes the snapshot that changes count from.
    explicit PackageWatcher(std::filesystem::path folder, Wait wait = &PackageWatcher::waitSettleTime);

    // Returns the changed paths relative to the folder, in sorted order, leaving out the files that were still changing.
    [[nodiscard]] std::vector<std::string> scan();

    // Takes the rules of the files that count besides those of the package from any thread, for the next scan, which counts no file that the rules add or drop as a change.
    void setRules(std::vector<Rule> value);

    // Tells whether a package path is one whose changes count: `haylen.json`, the index of the ids of the assets, a file under `content`, a Lua module under `source`, and the `plugin.json` and the Lua modules under `source` of a plugin, none of them hidden or a backup.
    [[nodiscard]] static bool isWatched(std::string_view path);

    // Tells whether a path is hidden or a backup, such as the swap file of an editor, which never counts.
    [[nodiscard]] static bool isIgnored(std::string_view path);

    // Tells whether a folder is `source` or `content` of the app or of a plugin or lies inside one of them, where the files of rules live.
    [[nodiscard]] static bool isPackageFolder(std::string_view folder);

    // Tells whether a rule names a path that is not hidden or a backup.
    [[nodiscard]] static bool matches(const Rule& rule, std::string_view path);

    // Tells whether a package path is one that `isWatched` names or a file of a package folder that one of the rules names.
    [[nodiscard]] static bool watches(std::span<const Rule> watchRules, std::string_view path);

  private:
    static constexpr std::array<std::string_view, 6> kBackupExtensions{".swp", ".swo", ".swx", ".tmp", ".bak", ".orig"};

    struct Stamp {
        std::filesystem::file_time_type time;
        std::uintmax_t size = 0;

        friend bool operator==(const Stamp&, const Stamp&) = default;
    };

    static void waitSettleTime();

    [[nodiscard]] std::map<std::string, Stamp> snapshot(std::span<const Rule> watchRules) const;
    [[nodiscard]] Stamp stamp(const std::string& path) const;

    // Takes the rules that `setRules` left since the last scan into `rules`, and returns whether there were any.
    bool takeRules();

    std::filesystem::path root;
    Wait waitToSettle;
    std::map<std::string, Stamp> files;
    std::vector<Rule> rules;
    std::mutex pendingMutex;
    std::vector<Rule> pendingRules;
    bool rulesChanged = false;
};

} // namespace haylen::io
