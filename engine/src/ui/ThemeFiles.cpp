#include "ui/ThemeFiles.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace haylen::ui {

void ThemeFiles::add(const Shared& asset, core::Connection added) {
    std::erase_if(files, [](const File& file) { return file.asset.expired(); });
    File* file = find(asset);
    if (file == nullptr) {
        files.push_back({.key = std::to_string(nextKey++), .asset = asset, .added = std::move(added)});
        return;
    }

    file->added.disconnect();
    file->added = std::move(added);
    file->added.setBlocked(file->held && holds.find(file->key) == nullptr);
}

core::Connection ThemeFiles::hold(const Shared& asset, core::Lifetime lifetime) {
    File* file = find(asset);
    if (file == nullptr) {
        throw std::logic_error("A theme file is held only once its asset added its theme.");
    }

    file->held = true;
    file->added.setBlocked(false);
    return holds.put(file->key, asset, std::move(lifetime));
}

void ThemeFiles::follow() {
    const std::uint64_t revision = holds.getRevision();
    if (revision == followed) {
        return;
    }

    followed = revision;
    for (File& file : files) {
        if (file.held) {
            file.added.setBlocked(holds.find(file.key) == nullptr);
        }
    }
}

void ThemeFiles::clear() noexcept {
    files.clear();
    holds.clear();
}

ThemeFiles::File* ThemeFiles::find(const Shared& asset) noexcept {
    const auto found = std::ranges::find_if(files, [&asset](const File& file) { return file.asset.lock() == asset; });
    return found == files.end() ? nullptr : &*found;
}

} // namespace haylen::ui
