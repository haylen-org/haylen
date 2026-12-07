#include "haylen/core/Names.hpp"

#include <deque>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace haylen::core {

struct Names::Table {
    std::mutex mutex;
    std::deque<std::string> texts;
    std::unordered_map<std::string_view, HaylenName> names;
};

HaylenName Names::intern(std::string_view text) {
    if (text.empty()) {
        return 0;
    }

    Table& table = getTable();
    const std::scoped_lock lock(table.mutex);
    if (const auto found = table.names.find(text); found != table.names.end()) {
        return found->second;
    }

    if (table.texts.size() >= std::numeric_limits<HaylenName>::max()) {
        throw std::length_error("The process interned more names than a name can count.");
    }

    const std::string& kept = table.texts.emplace_back(text);
    const auto name = static_cast<HaylenName>(table.texts.size());
    table.names.emplace(kept, name);
    return name;
}

std::string_view Names::getText(HaylenName name) noexcept {
    Table& table = getTable();
    const std::scoped_lock lock(table.mutex);
    if (name == 0 || name > table.texts.size()) {
        return {};
    }

    return table.texts[name - 1];
}

// Plugins of the process may intern names until the process ends, so the table is never destroyed.
Names::Table& Names::getTable() noexcept {
    static Table& table = *new Table();
    return table;
}

} // namespace haylen::core
